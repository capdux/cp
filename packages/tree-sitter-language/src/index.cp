// Source: crates.io/tree-sitter-language@0.1.9 (https://github.com/tree-sitter/tree-sitter, MIT) | Upstream LOC: 23 -> CP LOC: 24 (104.3%)
// `LanguageFn` wraps a C ABI function returning an opaque pointer to a Tree-sitter grammar.

pub const RawLanguageFn = *const fn () callconv(.c) *const anyopaque;

pub struct LanguageFn {
    pub raw: *const fn () callconv(.c) *const anyopaque,

    pub static fn fromRaw(f: RawLanguageFn): LanguageFn {
        return LanguageFn{ .raw = f };
    }

    pub fn intoRaw(): RawLanguageFn {
        return _.raw;
    }

    pub fn call(): *const anyopaque {
        return _.raw();
    }

    pub fn eql(other: LanguageFn): bool {
        return unsafe { @intFromPtr(_.raw) == @intFromPtr(other.raw) };
    }
}
