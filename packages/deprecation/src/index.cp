// Source: npm/deprecation@2.3.1 (https://github.com/gr2m/deprecation, ISC) | Upstream LOC: 13 -> CP LOC: 13 (100.0%)
pub struct Deprecation {
    name: string = "Deprecation";
    message: string;

    pub static fn init(message: string): Deprecation {
        return Deprecation{ name: "Deprecation", message: message };
    }

    pub fn isDeprecation(): bool {
        return _.name.len == 11;
    }
}
