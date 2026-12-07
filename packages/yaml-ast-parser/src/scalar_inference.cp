// YAML 1.2 Core Schema scalar type inference, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { isDigit, isHexDigit } from "cap:ascii";
import { YAMLNode } from "./ast.cp";

pub enum ScalarType {
    yaml_null,
    yaml_bool,
    yaml_int,
    yaml_float,
    yaml_string,
}

pub fn isYamlNullStr(input: []const u8): bool {
    return input.len == 0 ||
        std.mem.eql(u8, input, "~") ||
        std.mem.eql(u8, input, "null") ||
        std.mem.eql(u8, input, "Null") ||
        std.mem.eql(u8, input, "NULL");
}

pub fn isYamlTrueStr(input: []const u8): bool {
    return std.mem.eql(u8, input, "true") ||
        std.mem.eql(u8, input, "True") ||
        std.mem.eql(u8, input, "TRUE");
}

pub fn isYamlFalseStr(input: []const u8): bool {
    return std.mem.eql(u8, input, "false") ||
        std.mem.eql(u8, input, "False") ||
        std.mem.eql(u8, input, "FALSE");
}

pub fn parseYamlBoolean(input: []const u8): !bool {
    if (isYamlTrueStr(input)) return true;
    if (isYamlFalseStr(input)) return false;
    return error.InvalidYamlBoolean;
}

pub fn isYamlBase10Int(input: []const u8): bool {
    if (input.len == 0) return false;
    let i: usize = 0;
    if (input[0] == '+' || input[0] == '-') i = 1;
    if (i >= input.len) return false;
    while (i < input.len) : (i += 1) {
        if (!isDigit(input[i])) return false;
    }
    return true;
}

pub fn isYamlBase8Int(input: []const u8): bool {
    if (input.len < 3) return false;
    if (input[0] != '0' || input[1] != 'o') return false;
    for (i of 2..input.len) {
        if (input[i] < '0' || input[i] > '7') return false;
    }
    return true;
}

pub fn isYamlBase16Int(input: []const u8): bool {
    if (input.len < 3) return false;
    if (input[0] != '0' || input[1] != 'x') return false;
    for (i of 2..input.len) {
        if (!isHexDigit(input[i])) return false;
    }
    return true;
}

pub fn parseYamlInteger(input: []const u8): !i64 {
    if (isYamlBase8Int(input)) {
        return std.fmt.parseInt(i64, input[2..input.len], 8) catch return error.InvalidYamlInteger;
    }
    if (isYamlBase16Int(input)) {
        return std.fmt.parseInt(i64, input[2..input.len], 16) catch return error.InvalidYamlInteger;
    }
    if (isYamlBase10Int(input)) {
        const s = if (input[0] == '+') input[1..input.len] else input;
        return std.fmt.parseInt(i64, s, 10) catch return error.InvalidYamlInteger;
    }
    return error.InvalidYamlInteger;
}

pub fn isYamlNanStr(input: []const u8): bool {
    return std.mem.eql(u8, input, ".nan") ||
        std.mem.eql(u8, input, ".NaN") ||
        std.mem.eql(u8, input, ".NAN");
}

pub fn isYamlInfStr(input: []const u8): bool {
    let s = input;
    if (s.len > 0 && (s[0] == '+' || s[0] == '-')) s = s[1..s.len];
    return std.mem.eql(u8, s, ".inf") ||
        std.mem.eql(u8, s, ".Inf") ||
        std.mem.eql(u8, s, ".INF");
}

pub fn isYamlFloatLiteral(input: []const u8): bool {
    if (input.len == 0) return false;
    let i: usize = 0;
    if (input[0] == '+' || input[0] == '-') i = 1;
    if (i >= input.len) return false;

    let int_digits: usize = 0;
    while (i < input.len && isDigit(input[i])) : (i += 1) {
        int_digits += 1;
    }

    let has_dot = false;
    let frac_digits: usize = 0;
    if (i < input.len && input[i] == '.') {
        has_dot = true;
        i += 1;
        while (i < input.len && isDigit(input[i])) : (i += 1) {
            frac_digits += 1;
        }
    }

    if (int_digits == 0 && frac_digits == 0) return false;
    if (!has_dot && int_digits == 0) return false;

    let has_exp = false;
    if (i < input.len && (input[i] == 'e' || input[i] == 'E')) {
        has_exp = true;
        i += 1;
        if (i < input.len && (input[i] == '+' || input[i] == '-')) i += 1;
        let exp_digits: usize = 0;
        while (i < input.len && isDigit(input[i])) : (i += 1) {
            exp_digits += 1;
        }
        if (exp_digits == 0) return false;
    }

    if (i != input.len) return false;
    return has_dot || has_exp;
}

pub fn parseYamlFloat(input: []const u8): !f64 {
    if (isYamlNanStr(input)) return std.math.nan(f64);
    if (isYamlInfStr(input)) {
        if (input.len > 0 && input[0] == '-') return -std.math.inf(f64);
        return std.math.inf(f64);
    }
    if (isYamlFloatLiteral(input) || isYamlBase10Int(input)) {
        return std.fmt.parseFloat(f64, input) catch return error.InvalidYamlFloat;
    }
    return error.InvalidYamlFloat;
}

// Determines the type of a scalar according to the YAML 1.2 Core Schema.
pub fn determineScalarType(node: (*YAMLNode)?): ScalarType {
    if (node == null) return .yaml_null;
    const n = node.?;
    if (n.double_quoted || n.single_quoted || !n.plain_scalar) {
        return .yaml_string;
    }
    const v = n.value;
    if (isYamlNullStr(v)) return .yaml_null;
    if (isYamlTrueStr(v) || isYamlFalseStr(v)) return .yaml_bool;
    if (isYamlBase10Int(v) || isYamlBase8Int(v) || isYamlBase16Int(v)) return .yaml_int;
    if (isYamlFloatLiteral(v) || isYamlInfStr(v) || isYamlNanStr(v)) return .yaml_float;
    return .yaml_string;
}
