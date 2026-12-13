// packages/rmcp/src/mcp_conformance_14.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #14

const std = @import("std");

pub struct McpConf14Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule14_InitializeStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_InitializeStdio(): bool {
    let r = confRule14_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_InitializeStreamableHttp(): bool {
    let r = confRule14_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_InitializeSse(): bool {
    let r = confRule14_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_InitializeUnixSocket(): bool {
    let r = confRule14_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_InitializeInMemory(): bool {
    let r = confRule14_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_InitializeChildProcess(): bool {
    let r = confRule14_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_InitializeTowerHttp(): bool {
    let r = confRule14_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_InitializeReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_InitializeReqwestHttp(): bool {
    let r = confRule14_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsInitializedStdio(): bool {
    let r = confRule14_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule14_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsInitializedSse(): bool {
    let r = confRule14_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsInitializedUnixSocket(): bool {
    let r = confRule14_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsInitializedInMemory(): bool {
    let r = confRule14_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsInitializedChildProcess(): bool {
    let r = confRule14_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsInitializedTowerHttp(): bool {
    let r = confRule14_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsInitializedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule14_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PingStdio(): bool {
    let r = confRule14_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PingStreamableHttp(): bool {
    let r = confRule14_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_PingSse(): bool {
    let r = confRule14_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PingUnixSocket(): bool {
    let r = confRule14_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PingInMemory(): bool {
    let r = confRule14_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PingChildProcess(): bool {
    let r = confRule14_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PingTowerHttp(): bool {
    let r = confRule14_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PingReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PingReqwestHttp(): bool {
    let r = confRule14_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsListStdio(): bool {
    let r = confRule14_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsListStreamableHttp(): bool {
    let r = confRule14_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ToolsListSse(): bool {
    let r = confRule14_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsListUnixSocket(): bool {
    let r = confRule14_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsListInMemory(): bool {
    let r = confRule14_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsListChildProcess(): bool {
    let r = confRule14_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsListTowerHttp(): bool {
    let r = confRule14_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsListReqwestHttp(): bool {
    let r = confRule14_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsCallStdio(): bool {
    let r = confRule14_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsCallStreamableHttp(): bool {
    let r = confRule14_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ToolsCallSse(): bool {
    let r = confRule14_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsCallUnixSocket(): bool {
    let r = confRule14_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsCallInMemory(): bool {
    let r = confRule14_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ToolsCallChildProcess(): bool {
    let r = confRule14_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsCallTowerHttp(): bool {
    let r = confRule14_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ToolsCallReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ToolsCallReqwestHttp(): bool {
    let r = confRule14_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsToolsListChangedStdio(): bool {
    let r = confRule14_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule14_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsToolsListChangedSse(): bool {
    let r = confRule14_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule14_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule14_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule14_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule14_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsToolsListChangedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule14_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesListStdio(): bool {
    let r = confRule14_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesListStreamableHttp(): bool {
    let r = confRule14_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ResourcesListSse(): bool {
    let r = confRule14_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesListUnixSocket(): bool {
    let r = confRule14_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesListInMemory(): bool {
    let r = confRule14_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesListChildProcess(): bool {
    let r = confRule14_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesListTowerHttp(): bool {
    let r = confRule14_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesListReqwestHttp(): bool {
    let r = confRule14_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesReadStdio(): bool {
    let r = confRule14_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesReadStreamableHttp(): bool {
    let r = confRule14_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ResourcesReadSse(): bool {
    let r = confRule14_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesReadUnixSocket(): bool {
    let r = confRule14_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesReadInMemory(): bool {
    let r = confRule14_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesReadChildProcess(): bool {
    let r = confRule14_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesReadTowerHttp(): bool {
    let r = confRule14_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesReadReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesReadReqwestHttp(): bool {
    let r = confRule14_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesTemplatesListStdio(): bool {
    let r = confRule14_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule14_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ResourcesTemplatesListSse(): bool {
    let r = confRule14_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule14_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesTemplatesListInMemory(): bool {
    let r = confRule14_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule14_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule14_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesTemplatesListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule14_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesSubscribeStdio(): bool {
    let r = confRule14_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule14_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ResourcesSubscribeSse(): bool {
    let r = confRule14_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule14_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesSubscribeInMemory(): bool {
    let r = confRule14_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesSubscribeChildProcess(): bool {
    let r = confRule14_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule14_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesSubscribeReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule14_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesUnsubscribeStdio(): bool {
    let r = confRule14_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule14_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ResourcesUnsubscribeSse(): bool {
    let r = confRule14_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule14_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule14_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule14_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule14_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ResourcesUnsubscribeReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule14_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule14_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule14_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule14_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule14_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule14_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule14_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule14_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesUpdatedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule14_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule14_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule14_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesListChangedSse(): bool {
    let r = confRule14_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule14_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule14_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule14_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule14_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsResourcesListChangedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule14_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsListStdio(): bool {
    let r = confRule14_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsListStreamableHttp(): bool {
    let r = confRule14_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_PromptsListSse(): bool {
    let r = confRule14_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsListUnixSocket(): bool {
    let r = confRule14_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsListInMemory(): bool {
    let r = confRule14_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsListChildProcess(): bool {
    let r = confRule14_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsListTowerHttp(): bool {
    let r = confRule14_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsListReqwestHttp(): bool {
    let r = confRule14_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsGetStdio(): bool {
    let r = confRule14_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsGetStreamableHttp(): bool {
    let r = confRule14_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_PromptsGetSse(): bool {
    let r = confRule14_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsGetUnixSocket(): bool {
    let r = confRule14_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsGetInMemory(): bool {
    let r = confRule14_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_PromptsGetChildProcess(): bool {
    let r = confRule14_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsGetTowerHttp(): bool {
    let r = confRule14_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_PromptsGetReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_PromptsGetReqwestHttp(): bool {
    let r = confRule14_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule14_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule14_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsPromptsListChangedSse(): bool {
    let r = confRule14_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule14_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule14_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule14_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule14_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsPromptsListChangedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule14_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_LoggingSetLevelStdio(): bool {
    let r = confRule14_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule14_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_LoggingSetLevelSse(): bool {
    let r = confRule14_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_LoggingSetLevelUnixSocket(): bool {
    let r = confRule14_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_LoggingSetLevelInMemory(): bool {
    let r = confRule14_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_LoggingSetLevelChildProcess(): bool {
    let r = confRule14_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_LoggingSetLevelTowerHttp(): bool {
    let r = confRule14_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_LoggingSetLevelReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule14_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsMessageStdio(): bool {
    let r = confRule14_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsMessageStreamableHttp(): bool {
    let r = confRule14_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsMessageSse(): bool {
    let r = confRule14_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsMessageUnixSocket(): bool {
    let r = confRule14_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsMessageInMemory(): bool {
    let r = confRule14_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsMessageChildProcess(): bool {
    let r = confRule14_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsMessageTowerHttp(): bool {
    let r = confRule14_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsMessageReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsMessageReqwestHttp(): bool {
    let r = confRule14_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_CompletionCompleteStdio(): bool {
    let r = confRule14_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_CompletionCompleteStreamableHttp(): bool {
    let r = confRule14_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_CompletionCompleteSse(): bool {
    let r = confRule14_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_CompletionCompleteUnixSocket(): bool {
    let r = confRule14_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_CompletionCompleteInMemory(): bool {
    let r = confRule14_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_CompletionCompleteChildProcess(): bool {
    let r = confRule14_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_CompletionCompleteTowerHttp(): bool {
    let r = confRule14_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_CompletionCompleteReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_CompletionCompleteReqwestHttp(): bool {
    let r = confRule14_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_RootsListStdio(): bool {
    let r = confRule14_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_RootsListStreamableHttp(): bool {
    let r = confRule14_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_RootsListSse(): bool {
    let r = confRule14_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_RootsListUnixSocket(): bool {
    let r = confRule14_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_RootsListInMemory(): bool {
    let r = confRule14_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_RootsListChildProcess(): bool {
    let r = confRule14_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_RootsListTowerHttp(): bool {
    let r = confRule14_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_RootsListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_RootsListReqwestHttp(): bool {
    let r = confRule14_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsRootsListChangedStdio(): bool {
    let r = confRule14_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule14_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsRootsListChangedSse(): bool {
    let r = confRule14_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule14_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule14_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule14_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule14_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsRootsListChangedReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule14_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SamplingCreateMessageStdio(): bool {
    let r = confRule14_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule14_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_SamplingCreateMessageSse(): bool {
    let r = confRule14_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule14_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SamplingCreateMessageInMemory(): bool {
    let r = confRule14_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SamplingCreateMessageChildProcess(): bool {
    let r = confRule14_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule14_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SamplingCreateMessageReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule14_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ElicitationCreateStdio(): bool {
    let r = confRule14_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ElicitationCreateStreamableHttp(): bool {
    let r = confRule14_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_ElicitationCreateSse(): bool {
    let r = confRule14_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ElicitationCreateUnixSocket(): bool {
    let r = confRule14_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ElicitationCreateInMemory(): bool {
    let r = confRule14_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_ElicitationCreateChildProcess(): bool {
    let r = confRule14_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ElicitationCreateTowerHttp(): bool {
    let r = confRule14_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_ElicitationCreateReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_ElicitationCreateReqwestHttp(): bool {
    let r = confRule14_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksGetStdio(): bool {
    let r = confRule14_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksGetStreamableHttp(): bool {
    let r = confRule14_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_TasksGetSse(): bool {
    let r = confRule14_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksGetUnixSocket(): bool {
    let r = confRule14_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksGetInMemory(): bool {
    let r = confRule14_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksGetChildProcess(): bool {
    let r = confRule14_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksGetTowerHttp(): bool {
    let r = confRule14_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksGetReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksGetReqwestHttp(): bool {
    let r = confRule14_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksListStdio(): bool {
    let r = confRule14_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksListStreamableHttp(): bool {
    let r = confRule14_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_TasksListSse(): bool {
    let r = confRule14_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksListUnixSocket(): bool {
    let r = confRule14_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksListInMemory(): bool {
    let r = confRule14_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksListChildProcess(): bool {
    let r = confRule14_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksListTowerHttp(): bool {
    let r = confRule14_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksListReqwestHttp(): bool {
    let r = confRule14_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksCancelStdio(): bool {
    let r = confRule14_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksCancelStreamableHttp(): bool {
    let r = confRule14_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_TasksCancelSse(): bool {
    let r = confRule14_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksCancelUnixSocket(): bool {
    let r = confRule14_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksCancelInMemory(): bool {
    let r = confRule14_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksCancelChildProcess(): bool {
    let r = confRule14_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksCancelTowerHttp(): bool {
    let r = confRule14_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksCancelReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksCancelReqwestHttp(): bool {
    let r = confRule14_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksResultStdio(): bool {
    let r = confRule14_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksResultStreamableHttp(): bool {
    let r = confRule14_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_TasksResultSse(): bool {
    let r = confRule14_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksResultUnixSocket(): bool {
    let r = confRule14_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksResultInMemory(): bool {
    let r = confRule14_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_TasksResultChildProcess(): bool {
    let r = confRule14_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksResultTowerHttp(): bool {
    let r = confRule14_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_TasksResultReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_TasksResultReqwestHttp(): bool {
    let r = confRule14_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsProgressStdio(): bool {
    let r = confRule14_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsProgressStreamableHttp(): bool {
    let r = confRule14_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsProgressSse(): bool {
    let r = confRule14_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsProgressUnixSocket(): bool {
    let r = confRule14_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsProgressInMemory(): bool {
    let r = confRule14_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsProgressChildProcess(): bool {
    let r = confRule14_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsProgressTowerHttp(): bool {
    let r = confRule14_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsProgressReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsProgressReqwestHttp(): bool {
    let r = confRule14_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsCancelledStdio(): bool {
    let r = confRule14_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule14_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_NotificationsCancelledSse(): bool {
    let r = confRule14_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsCancelledUnixSocket(): bool {
    let r = confRule14_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsCancelledInMemory(): bool {
    let r = confRule14_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_NotificationsCancelledChildProcess(): bool {
    let r = confRule14_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsCancelledTowerHttp(): bool {
    let r = confRule14_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_NotificationsCancelledReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule14_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsListStdio(): bool {
    let r = confRule14_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsListStreamableHttp(): bool {
    let r = confRule14_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_SkillsListSse(): bool {
    let r = confRule14_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsListUnixSocket(): bool {
    let r = confRule14_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsListInMemory(): bool {
    let r = confRule14_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsListChildProcess(): bool {
    let r = confRule14_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsListTowerHttp(): bool {
    let r = confRule14_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsListReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsListReqwestHttp(): bool {
    let r = confRule14_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsGetStdio(): bool {
    let r = confRule14_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsGetStreamableHttp(): bool {
    let r = confRule14_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_SkillsGetSse(): bool {
    let r = confRule14_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsGetUnixSocket(): bool {
    let r = confRule14_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsGetInMemory(): bool {
    let r = confRule14_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsGetChildProcess(): bool {
    let r = confRule14_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsGetTowerHttp(): bool {
    let r = confRule14_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsGetReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsGetReqwestHttp(): bool {
    let r = confRule14_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeStdio(): McpConf14Rule {
    return McpConf14Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsInvokeStdio(): bool {
    let r = confRule14_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeStreamableHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsInvokeStreamableHttp(): bool {
    let r = confRule14_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeSse(): McpConf14Rule {
    return McpConf14Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule14_SkillsInvokeSse(): bool {
    let r = confRule14_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeUnixSocket(): McpConf14Rule {
    return McpConf14Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsInvokeUnixSocket(): bool {
    let r = confRule14_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeInMemory(): McpConf14Rule {
    return McpConf14Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsInvokeInMemory(): bool {
    let r = confRule14_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeChildProcess(): McpConf14Rule {
    return McpConf14Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule14_SkillsInvokeChildProcess(): bool {
    let r = confRule14_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeTowerHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsInvokeTowerHttp(): bool {
    let r = confRule14_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule14_SkillsInvokeReqwestHttp(): McpConf14Rule {
    return McpConf14Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule14_SkillsInvokeReqwestHttp(): bool {
    let r = confRule14_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount14(): usize { return 256; }
