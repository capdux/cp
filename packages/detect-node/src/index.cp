// Source: npm/detect-node@2.1.0 (https://github.com/iliakan/detect-node, MIT) | Upstream LOC: 6 -> CP LOC: 93 (1550.0%)

const std = @import("std");
const builtin = @import("builtin");

/// Canonical JavaScript `Object.prototype.toString.call(process)` tag in Node.js.
/// Only Node.JS has a `process` variable whose `[[Class]]` is `process`.
pub const NODE_PROCESS_TAG: []const u8 = "[object process]";

/// Compile-time detection of whether the current target is a native host runtime
/// (analogous to Node.js) rather than a freestanding/browser WebAssembly target.
pub const isNode: bool = detectCompileTimeNode();

/// Browser entry-point equivalent (`browser.js`: `module.exports = false`).
pub const isBrowserEntry: bool = false;

/// Default export equivalent (`index.js` / `index.esm.js`).
pub const defaultExport: bool = isNode;

/// Returns `true` when the compile target is a host OS runtime (non-freestanding,
/// non-WASM browser environment), matching the distinction between `index.js` and `browser.js`.
fn detectCompileTimeNode(): bool {
    return switch (builtin.os.tag) {
        .freestanding => false,
        .emscripten => false,
        else => !builtin.cpu.arch.isWasm(),
    };
}

/// Evaluates the exact upstream `detect-node` check against a `[[Class]]` string tag:
/// `Object.prototype.toString.call(typeof process !== 'undefined' ? process : 0) === '[object process]'`.
pub fn detectNodeFromTag(objectTag: []const u8): bool {
    return std.mem.eql(u8, objectTag, NODE_PROCESS_TAG);
}

/// Evaluates the exact upstream `detect-node` expression given whether `process`
/// is defined and, if so, its `Object.prototype.toString` tag.
pub fn detectNodeFromEnv(hasProcess: bool, processTag: ([]const u8)?): bool {
    if (!hasProcess) {
        return false;
    }
    if (tag := processTag) {
        return detectNodeFromTag(tag);
    }
    return false;
}

/// Returns `true` if the current runtime is a native/Node-like environment
/// rather than a browser/freestanding target.
pub fn detectNode(): bool {
    return isNode;
}

/// Returns `false`, matching `detect-node/browser.js` (`module.exports = false`).
pub fn detectBrowserEntry(): bool {
    return isBrowserEntry;
}

/// Snapshot of runtime detection metadata.
pub struct RuntimeInfo {
    /// Whether the runtime is detected as Node.js / native host.
    is_node: bool,
    /// Whether the runtime is detected as a browser / freestanding environment.
    is_browser: bool,
    /// The `Object.prototype.toString` tag representing the global process object.
    object_tag: []const u8,

    /// Detects the current runtime environment.
    pub static fn detect(): RuntimeInfo {
        if (isNode) {
            return RuntimeInfo{
                .is_node = true,
                .is_browser = false,
                .object_tag = NODE_PROCESS_TAG,
            };
        }
        return RuntimeInfo{
            .is_node = false,
            .is_browser = true,
            .object_tag = "[object Number]",
        };
    }

    /// Creates a `RuntimeInfo` from an explicit `Object.prototype.toString` tag.
    pub static fn fromTag(tag: []const u8): RuntimeInfo {
        const matched = detectNodeFromTag(tag);
        return RuntimeInfo{
            .is_node = matched,
            .is_browser = !matched,
            .object_tag = tag,
        };
    }
}
