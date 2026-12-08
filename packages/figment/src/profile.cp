// Configuration Profile: case-insensitive string identifying a configuration layer.
// Mirrors `figment::Profile` and `figment::profile::ProfileTag`.

const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import { Uncased, UncasedStr, CaseOrder, uncasedCmp, uncasedHash } from "./uncased.cp";

/// 2-bit profile tag packed into the top 2 bits of `Tag`.
pub enum ProfileTag {
    Default = 0,
    Global = 1,
    Custom = 3,

    /// Decodes a 2-bit integer into a `ProfileTag`.
    static fn fromBits(bits: u8): ProfileTag {
        if (bits == 0) return .Default;
        if (bits == 1) return .Global;
        return .Custom;
    }

    /// Encodes `ProfileTag` into its 2-bit integer representation.
    fn toBits(): u8 {
        return switch (_) {
            .Default => 0,
            .Global => 1,
            .Custom => 3,
        };
    }

    /// Converts a `ProfileTag` back into a `Profile` if it is Default or Global.
    /// Returns `null` for `ProfileTag.Custom`.
    fn toProfile(): Profile? {
        return switch (_) {
            .Default => Profile.Default(),
            .Global => Profile.Global(),
            .Custom => null,
        };
    }

    /// Formats `ProfileTag` as a debug string.
    fn name(): []const u8 {
        return switch (_) {
            .Default => "Default",
            .Global => "Global",
            .Custom => "Custom",
        };
    }
}

/// A configuration profile: effectively a case-insensitive string.
///
/// Built-in profiles:
/// - `Profile.Default()` (`"default"`): lowest priority fallback layer.
/// - `Profile.Global()` (`"global"`): highest priority override layer.
/// - Any other name is a custom profile (e.g., `"debug"`, `"release"`, `"staging"`).
pub struct Profile {
    inner: Uncased = Uncased.fromBorrowed("default"),

    /// The default profile: `"default"`.
    static fn Default(): Profile {
        return Profile{ inner: Uncased.fromBorrowed("default") };
    }

    /// The global profile: `"global"`.
    static fn Global(): Profile {
        return Profile{ inner: Uncased.fromBorrowed("global") };
    }

    /// Constructs a borrowed `Profile` with the given static/borrowed name.
    static fn constNew(name: []const u8): Profile {
        return Profile{ inner: Uncased.fromBorrowed(name) };
    }

    /// Constructs an owned `Profile` with the given name allocated on `alloc`.
    static fn new(alloc: std.mem.Allocator, name: []const u8): Profile! {
        const u = Uncased.fromOwned(alloc, name)?;
        return Profile{ inner: u };
    }

    /// Constructs a `Profile` from an existing `Uncased`.
    static fn fromUncased(u: Uncased): Profile {
        return Profile{ inner: u };
    }

    /// Alias for `Profile.constNew(name)` for ergonomic profile selection.
    static fn custom(name: []const u8): Profile {
        return Profile.constNew(name);
    }

    /// Looks up a profile name from a slice of `(key, value)` environment pairs.
    /// Matching on `key` is ASCII case-insensitive with whitespace trimmed.
    static fn fromEnvSlice(
        alloc: std.mem.Allocator,
        key: []const u8,
        env_keys: []const []const u8,
        env_vals: []const []const u8,
    ): Profile?! {
        const count = if (env_keys.len < env_vals.len) env_keys.len else env_vals.len;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            if (eqIgnoreCase(trim(env_keys[i]), key)) {
                return Profile.new(alloc, env_vals[i])?;
            }
        }
        return null;
    }

    /// Constructs a `Profile` from the process environment variable `key`, if present.
    /// The search for `key` is ASCII case-insensitive.
    static fn fromEnv(alloc: std.mem.Allocator, key: []const u8): Profile?! {
        let idx: usize = 0;
        const envp = std.c.environ;
        while (true) : (idx += 1) {
            const entry_opt = unsafe { envp[idx] };
            const entry = entry_opt orelse break;
            const span = std.mem.span(entry);
            const eq_pos = std.mem.indexOfScalar(u8, span, '=') orelse continue;
            const env_key = trim(span[0..eq_pos]);
            if (eqIgnoreCase(env_key, key)) {
                const env_val = span[eq_pos + 1 .. span.len];
                return Profile.new(alloc, env_val)?;
            }
        }
        return null;
    }

    /// Constructs a `Profile` from the process environment variable `var_name`,
    /// or returns `fallback` if not present.
    static fn fromEnvOr(alloc: std.mem.Allocator, var_name: []const u8, fallback: Profile): Profile! {
        const found = Profile.fromEnv(alloc, var_name)?;
        if (p := found) {
            return p;
        }
        return fallback.clone(alloc);
    }

    /// Returns the underlying case-preserved string slice.
    fn asStr(): []const u8 {
        return _.inner.asStr();
    }

    /// Returns the underlying `UncasedStr` view.
    fn asUncasedStr(): UncasedStr {
        return _.inner.asUncasedStr();
    }

    /// Returns `true` iff `self` case-insensitively starts with `prefix`.
    fn hasPrefix(prefix: []const u8): bool {
        return _.inner.hasPrefix(prefix);
    }

    /// Returns `true` iff `self` is `"default"` (case-insensitive).
    fn isDefault(): bool {
        return eqIgnoreCase(_.inner.asStr(), "default");
    }

    /// Returns `true` iff `self` is `"global"` (case-insensitive).
    fn isGlobal(): bool {
        return eqIgnoreCase(_.inner.asStr(), "global");
    }

    /// Returns `true` iff `self` is neither `"default"` nor `"global"`.
    fn isCustom(): bool {
        return !_.isDefault() && !_.isGlobal();
    }

    /// Returns the 2-bit `ProfileTag` for this profile.
    fn profileTag(): ProfileTag {
        if (_.isDefault()) return .Default;
        if (_.isGlobal()) return .Global;
        return .Custom;
    }

    /// Case-insensitive equality with another `Profile`.
    fn eq(other: Profile): bool {
        return _.inner.eq(other.inner);
    }

    /// Case-insensitive equality with a string slice.
    fn eqStr(other: []const u8): bool {
        return _.inner.eqStr(other);
    }

    /// Case-insensitive lexicographical comparison.
    fn cmp(other: Profile): CaseOrder {
        return uncasedCmp(_.inner.asStr(), other.inner.asStr());
    }

    /// Case-insensitive 64-bit hash.
    fn hash(): u64 {
        return uncasedHash(_.inner.asStr());
    }

    /// Clones this `Profile`.
    fn clone(alloc: std.mem.Allocator): Profile! {
        const u = _.inner.clone(alloc)?;
        return Profile{ inner: u };
    }

    /// Frees any owned memory.
    fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }
}
