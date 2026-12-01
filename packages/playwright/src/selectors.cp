// Source: Absorbed from _ref/playwright/packages/playwright-core/src/client/selectors.ts | Synced: 2026-12-01
// ============================================================================
// packages/playwright/src/selectors.cp — Custom Selector Engine Registry
// Zero-allocation global registry for `selectors.register(name, script)` and
// `selectors.setTestIdAttribute(attr)` aligned with Playwright's Selectors API.
// ============================================================================

const std = @import("std");
import { PlaywrightError } from "./network";

pub struct SelectorRegisterOptions {
    pub content_script: bool = false,
}

pub struct CustomSelectorEngine {
    pub name: []const u8 = "",
    pub script: []const u8 = "",
    pub content_script: bool = false,
}

const MAX_SELECTOR_ENGINES: usize = 64;
const MAX_ENGINE_NAME_LEN: usize = 128;
const MAX_ENGINE_SCRIPT_LEN: usize = 8192;
const MAX_TEST_ID_ATTR_LEN: usize = 128;

struct StoredSelectorEngine {
    used: bool = false,
    name_buf: [MAX_ENGINE_NAME_LEN]u8 = undefined,
    name_len: usize = 0,
    script_buf: [MAX_ENGINE_SCRIPT_LEN]u8 = undefined,
    script_len: usize = 0,
    content_script: bool = false,
}

let g_selector_engines: [MAX_SELECTOR_ENGINES]StoredSelectorEngine = undefined;
let g_selector_engines_inited: bool = false;
let g_selector_engine_count: usize = 0;

let g_test_id_attr_buf: [MAX_TEST_ID_ATTR_LEN]u8 = undefined;
let g_test_id_attr_len: usize = 0;

fn ensureInitialized() {
    if (g_selector_engines_inited) return;
    let i: usize = 0;
    while (i < MAX_SELECTOR_ENGINES) {
        g_selector_engines[i] = StoredSelectorEngine{};
        i += 1;
    }
    g_selector_engines_inited = true;
}

fn isValidEngineName(name: []const u8): bool {
    if (name.len == 0 || name.len > MAX_ENGINE_NAME_LEN) return false;
    for (c of name) {
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

pub struct Selectors {
    pub static fn register(name: []const u8, script: []const u8): void!PlaywrightError {
        return Selectors.registerWithOptions(name, script, .{});
    }

    pub static fn registerWithOptions(
        name: []const u8,
        script: []const u8,
        opts: SelectorRegisterOptions,
    ): void!PlaywrightError {
        if (!isValidEngineName(name) || script.len == 0) {
            return PlaywrightError.InvalidSelector;
        }
        if (script.len > MAX_ENGINE_SCRIPT_LEN) {
            return PlaywrightError.BufferTooSmall;
        }
        ensureInitialized();

        // Update existing engine in-place if already registered under the same name
        let i: usize = 0;
        while (i < MAX_SELECTOR_ENGINES) {
            if (g_selector_engines[i].used) {
                const existing_name = g_selector_engines[i].name_buf[0..g_selector_engines[i].name_len];
                if (std.mem.eql(u8, existing_name, name)) {
                    @memcpy(g_selector_engines[i].script_buf[0..script.len], script);
                    g_selector_engines[i].script_len = script.len;
                    g_selector_engines[i].content_script = opts.content_script;
                    return;
                }
            }
            i += 1;
        }

        // Insert into first free slot
        i = 0;
        while (i < MAX_SELECTOR_ENGINES) {
            if (!g_selector_engines[i].used) {
                @memcpy(g_selector_engines[i].name_buf[0..name.len], name);
                g_selector_engines[i].name_len = name.len;
                @memcpy(g_selector_engines[i].script_buf[0..script.len], script);
                g_selector_engines[i].script_len = script.len;
                g_selector_engines[i].content_script = opts.content_script;
                g_selector_engines[i].used = true;
                g_selector_engine_count += 1;
                return;
            }
            i += 1;
        }

        return PlaywrightError.BufferTooSmall;
    }

    pub static fn registeredCount(): usize {
        return g_selector_engine_count;
    }

    pub static fn findScript(name: []const u8): ([]const u8)? {
        if (name.len == 0 || !g_selector_engines_inited) return null;
        let i: usize = 0;
        while (i < MAX_SELECTOR_ENGINES) {
            if (g_selector_engines[i].used) {
                const existing_name = g_selector_engines[i].name_buf[0..g_selector_engines[i].name_len];
                if (std.mem.eql(u8, existing_name, name)) {
                    return g_selector_engines[i].script_buf[0..g_selector_engines[i].script_len];
                }
            }
            i += 1;
        }
        return null;
    }

    pub static fn hasEngine(name: []const u8): bool {
        return Selectors.findScript(name) != null;
    }

    pub static fn unregister(name: []const u8): bool {
        if (name.len == 0 || !g_selector_engines_inited) return false;
        let i: usize = 0;
        while (i < MAX_SELECTOR_ENGINES) {
            if (g_selector_engines[i].used) {
                const existing_name = g_selector_engines[i].name_buf[0..g_selector_engines[i].name_len];
                if (std.mem.eql(u8, existing_name, name)) {
                    g_selector_engines[i].used = false;
                    g_selector_engines[i].name_len = 0;
                    g_selector_engines[i].script_len = 0;
                    if (g_selector_engine_count > 0) {
                        g_selector_engine_count -= 1;
                    }
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    pub static fn clear() {
        ensureInitialized();
        let i: usize = 0;
        while (i < MAX_SELECTOR_ENGINES) {
            g_selector_engines[i].used = false;
            g_selector_engines[i].name_len = 0;
            g_selector_engines[i].script_len = 0;
            i += 1;
        }
        g_selector_engine_count = 0;
    }

    pub static fn setTestIdAttribute(attribute_name: []const u8): void!PlaywrightError {
        if (attribute_name.len == 0 || attribute_name.len > MAX_TEST_ID_ATTR_LEN) {
            return PlaywrightError.InvalidSelector;
        }
        @memcpy(g_test_id_attr_buf[0..attribute_name.len], attribute_name);
        g_test_id_attr_len = attribute_name.len;
    }

    pub static fn testIdAttribute(): []const u8 {
        if (g_test_id_attr_len == 0) return "data-testid";
        return g_test_id_attr_buf[0..g_test_id_attr_len];
    }
}

pub const selectors = Selectors;
