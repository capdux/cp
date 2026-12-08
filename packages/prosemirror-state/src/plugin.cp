const std = @import("std");

pub const MAX_PLUGINS: usize = 16;
pub const MAX_KEY_REGISTRY: usize = 32;

pub struct PluginKey {
    name: string = "key",
    id: u32 = 0,
}

pub struct PluginKeyEntry {
    name: string = "",
    counter: u32 = 0,
}

pub struct PluginKeyRegistry {
    entries: [MAX_KEY_REGISTRY]PluginKeyEntry = [PluginKeyEntry {}; MAX_KEY_REGISTRY],
    len: usize = 0,
}

pub fn createKeyRegistry(): PluginKeyRegistry {
    return PluginKeyRegistry {};
}

pub fn createPluginKey(reg: *PluginKeyRegistry, name: string): PluginKey {
    const base = if (name.len == 0) "key" else name;
    let i: usize = 0;
    while (i < reg.len) : (i += 1) {
        if (std.mem.eql(u8, reg.entries[i].name, base)) {
            reg.entries[i].counter += 1;
            return PluginKey { name: base, id: reg.entries[i].counter };
        }
    }
    if (reg.len < MAX_KEY_REGISTRY) {
        reg.entries[reg.len] = PluginKeyEntry { name: base, counter: 0 };
        reg.len += 1;
    }
    return PluginKey { name: base, id: 0 };
}

pub fn pluginKeyEq(a: PluginKey, b: PluginKey): bool {
    return a.id == b.id && std.mem.eql(u8, a.name, b.name);
}

pub struct PluginStateSlot {
    key: PluginKey = PluginKey {},
    intVal: i64 = 0,
    strVal: string = "",
    active: bool = false,
}

pub struct PluginHooks {
    initVal: (*const fn () i64)? = null,
    applyVal: (*const fn (prev: i64, docLen: usize, steps: usize) i64)? = null,
    filterTx: (*const fn (docLen: usize, steps: usize, hasMeta: bool) bool)? = null,
    appendStepText: (*const fn (docLen: usize, steps: usize) string?)? = null,
}

pub struct Plugin {
    key: PluginKey = PluginKey {},
    hooks: PluginHooks = PluginHooks {},
    editable: bool = true,
    active: bool = true,
}

pub fn createPlugin(key: PluginKey, hooks: PluginHooks): Plugin {
    return Plugin { key: key, hooks: hooks, editable: true, active: true };
}
