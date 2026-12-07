// Compile-time non-zero integer literal wrappers (mirrors nonzero_ext::literals).

/// Verify at compile time that `T` is a supported built-in integer type.
pub fn assertIntegerType(comptime T: type) {
    switch (@typeInfo(T)) {
        .int => {},
        else => @compileError("NonZero only supports integer types"),
    }
}

/// Wrapper representing a literal value verified to be non-zero at compile time.
pub fn NonZeroLiteral(comptime T: type): type {
    assertIntegerType(T);
    return struct {
        raw: T,

        /// Construct a `NonZeroLiteral` from a compile-time constant, failing compilation if zero.
        pub static fn init(comptime value: T): @This() {
            if (value == 0) {
                @compileError("nonzero-ext: literal value must be non-zero");
            }
            return @This(){ raw: value };
        }

        /// Return the underlying non-zero primitive value.
        pub fn get(): T {
            return _.raw;
        }
    };
}
