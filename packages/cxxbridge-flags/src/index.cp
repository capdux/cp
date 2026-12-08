// Source: crates.io/cxxbridge-flags@1.0.205 (https://github.com/dtolnay/cxx, MIT OR Apache-2.0) | Upstream LOC: 22 -> CP LOC: 23 (104.5%)
// Compiler configuration flags for the `cxx` and `cxx-build` crates.

pub const STD_CPP11: []const u8 = "c++11";
pub const STD_CPP14: []const u8 = "c++14";
pub const STD_CPP17: []const u8 = "c++17";
pub const STD_CPP20: []const u8 = "c++20";

pub const STD: []const u8 = STD_CPP11;

pub fn selectStd(cpp14: bool, cpp17: bool, cpp20: bool): []const u8 {
    let flag: []const u8 = STD_CPP11;
    if (cpp14) {
        flag = STD_CPP14;
    }
    if (cpp17) {
        flag = STD_CPP17;
    }
    if (cpp20) {
        flag = STD_CPP20;
    }
    return flag;
}
