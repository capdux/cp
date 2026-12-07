// Source: npm/at-least-node@1.0.0 (https://github.com/RyanZim/at-least-node, ISC) | Upstream LOC: 5 -> CP LOC: 5 (100.0%)
import { Version } from "cap:semver";
pub const DEFAULT_NODE_VERSION: []const u8 = "22.0.0";
pub fn atLeastVersion(current: []const u8, required: []const u8): bool { const n = Version.parseLoose(current) catch return false; const r = Version.parseLoose(required) catch return false; return n.major > r.major || (n.major == r.major && (n.minor > r.minor || (n.minor == r.minor && n.patch >= r.patch))); }
pub fn atLeastNode(required: []const u8): bool { return atLeastVersion(DEFAULT_NODE_VERSION, required); }
