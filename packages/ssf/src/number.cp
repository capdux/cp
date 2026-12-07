const std = @import("std");

pub struct FracResult {
    whole: i64,
    num: i64,
    den: i64,
}

pub fn frac(x: f64, D: i64, mixed: bool): FracResult {
    const sgn: f64 = if (x < 0.0) -1.0 else 1.0;
    let B = x * sgn;
    let P_2: i64 = 0;
    let P_1: i64 = 1;
    let P: i64 = 0;
    let Q_2: i64 = 1;
    let Q_1: i64 = 0;
    let Q: i64 = 0;
    let A: i64 = @intFromFloat(@floor(B));
    while (Q_1 < D) {
        A = @intFromFloat(@floor(B));
        P = A * P_1 + P_2;
        Q = A * Q_1 + Q_2;
        if ((B - @as(f64, @floatFromInt(A))) < 0.00000005) break;
        B = 1.0 / (B - @as(f64, @floatFromInt(A)));
        P_2 = P_1;
        P_1 = P;
        Q_2 = Q_1;
        Q_1 = Q;
    }
    if (Q > D) {
        if (Q_1 > D) {
            Q = Q_2;
            P = P_2;
        } else {
            Q = Q_1;
            P = P_1;
        }
    }
    const sgnI: i64 = if (x < 0.0) -1 else 1;
    if (!mixed) return FracResult{ whole: 0, num: sgnI * P, den: Q };
    const q: i64 = @divFloor(sgnI * P, Q);
    return FracResult{ whole: q, num: sgnI * P - q * Q, den: Q };
}

pub fn commaify(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    if (s.len <= 3) return try allocator.dupe(u8, s);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let j = s.len % 3;
    if (j > 0) {
        try out.appendSlice(allocator, s[0..j]);
    }
    while (j < s.len) {
        if (out.items.len > 0) try out.append(allocator, ',');
        try out.appendSlice(allocator, s[j..j + 3]);
        j += 3;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn generalFmtInt(allocator: std.mem.Allocator, v: i64): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{d}", .{v});
}

pub fn generalFmtNum(allocator: std.mem.Allocator, v: f64): ![]u8 {
    if (v == 0.0) return try allocator.dupe(u8, "0");
    const absV = @abs(v);
    const rounded = @round(v);
    if (@abs(v - rounded) < 1e-12 && absV < 1e11) {
        const iv: i64 = @intFromFloat(rounded);
        return try std.fmt.allocPrint(allocator, "{d}", .{iv});
    }
    if (absV >= 1e11 || (absV > 0.0 && absV < 1e-9)) {
        const expVal: i32 = @intFromFloat(@floor(@log10(absV)));
        const mant = v / std.math.pow(f64, 10.0, @floatFromInt(expVal));
        const signChar: u8 = if (expVal >= 0) '+' else '-';
        const absExp: u32 = @intCast(if (expVal < 0) -expVal else expVal);
        if (absExp < 10) {
            return try std.fmt.allocPrint(allocator, "{d:.5}E{c}0{d}", .{ mant, signChar, absExp });
        }
        return try std.fmt.allocPrint(allocator, "{d:.5}E{c}{d}", .{ mant, signChar, absExp });
    }
    let buf = try std.fmt.allocPrint(allocator, "{d:.10}", .{v});
    defer allocator.free(buf);
    if (std.mem.indexOfScalar(u8, buf, '.') != null) {
        let end = buf.len;
        while (end > 0 && buf[end - 1] == '0') end -= 1;
        if (end > 0 && buf[end - 1] == '.') end -= 1;
        return try allocator.dupe(u8, buf[0..end]);
    }
    return try allocator.dupe(u8, buf);
}

fn formatFixed(allocator: std.mem.Allocator, val: f64, decimals: usize): ![]u8 {
    const scale = std.math.pow(f64, 10.0, @floatFromInt(decimals));
    const rounded = @round(val * scale) / scale;
    const isNeg = rounded < 0.0;
    const av = if (isNeg) -rounded else rounded;
    const intPart: u64 = @intFromFloat(@floor(av + 1e-12));
    if (decimals == 0) {
        if (isNeg && intPart > 0) {
            return try std.fmt.allocPrint(allocator, "-{d}", .{intPart});
        }
        return try std.fmt.allocPrint(allocator, "{d}", .{intPart});
    }
    const fracScaled: u64 = @intFromFloat(@round((av - @floor(av + 1e-12)) * scale));
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (isNeg && (intPart > 0 || fracScaled > 0)) try out.append(allocator, '-');
    const intStr = try std.fmt.allocPrint(allocator, "{d}", .{intPart});
    defer allocator.free(intStr);
    try out.appendSlice(allocator, intStr);
    try out.append(allocator, '.');
    const fracStr = try std.fmt.allocPrint(allocator, "{d}", .{fracScaled});
    defer allocator.free(fracStr);
    if (fracStr.len < decimals) {
        for (i of 0..(decimals - fracStr.len)) {
            * = i;
            try out.append(allocator, '0');
        }
        try out.appendSlice(allocator, fracStr);
    } else {
        try out.appendSlice(allocator, fracStr[0..decimals]);
    }
    return try out.toOwnedSlice(allocator);
}

fn writeNumExp(allocator: std.mem.Allocator, fmt: []const u8, val: f64): ![]u8 {
    const ePos = std.mem.indexOfScalar(u8, fmt, 'E') orelse std.mem.indexOfScalar(u8, fmt, 'e') orelse return try generalFmtNum(allocator, val);
    const mantFmt = fmt[0..ePos];
    const expFmt = fmt[ePos + 1..];
    const showPlus = expFmt.len > 0 && expFmt[0] == '+';
    const expDigits = if (expFmt.len > 0 && (expFmt[0] == '+' || expFmt[0] == '-')) expFmt[1..] else expFmt;
    let minExpWidth: usize = 0;
    for (c of expDigits) {
        if (c == '0') minExpWidth += 1;
    }
    if (minExpWidth == 0) minExpWidth = 1;

    let decPlaces: usize = 0;
    if (dotPos := std.mem.indexOfScalar(u8, mantFmt, '.')) {
        for (i of dotPos + 1..mantFmt.len) {
            if (mantFmt[i] == '0' || mantFmt[i] == '#') decPlaces += 1;
        }
    }

    const isNeg = val < 0.0;
    const av = if (isNeg) -val else val;
    let expVal: i32 = 0;
    let mant: f64 = 0.0;
    if (av > 0.0) {
        expVal = @intFromFloat(@floor(@log10(av)));
        mant = av / std.math.pow(f64, 10.0, @floatFromInt(expVal));
        const scale = std.math.pow(f64, 10.0, @floatFromInt(decPlaces));
        if (@round(mant * scale) / scale >= 10.0) {
            mant /= 10.0;
            expVal += 1;
        }
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (isNeg) try out.append(allocator, '-');
    const mantStr = try formatFixed(allocator, mant, decPlaces);
    defer allocator.free(mantStr);
    try out.appendSlice(allocator, mantStr);
    try out.append(allocator, 'E');
    if (expVal < 0) {
        try out.append(allocator, '-');
    } else if (showPlus) {
        try out.append(allocator, '+');
    }
    const absExp: u32 = @intCast(if (expVal < 0) -expVal else expVal);
    const expNumStr = try std.fmt.allocPrint(allocator, "{d}", .{absExp});
    defer allocator.free(expNumStr);
    if (expNumStr.len < minExpWidth) {
        for (i of 0..(minExpWidth - expNumStr.len)) {
            * = i;
            try out.append(allocator, '0');
        }
    }
    try out.appendSlice(allocator, expNumStr);
    return try out.toOwnedSlice(allocator);
}

fn writeNumFrac(allocator: std.mem.Allocator, fmt: []const u8, val: f64): ![]u8 {
    const slashPos = std.mem.indexOfScalar(u8, fmt, '/') orelse return try generalFmtNum(allocator, val);
    const isNeg = val < 0.0;
    const av = if (isNeg) -val else val;
    const mixed = std.mem.indexOfScalar(u8, fmt[0..slashPos], ' ') != null;

    let denPart = fmt[slashPos + 1..];
    let denWidth: usize = 0;
    let fixedDen: i64 = 0;
    for (c of denPart) {
        if (c >= '0' && c <= '9') {
            fixedDen = fixedDen * 10 + @as(i64, c - '0');
        } else if (c == '?' || c == '#') {
            denWidth += 1;
        }
    }

    let maxDen: i64 = 9;
    if (fixedDen > 0) {
        maxDen = fixedDen;
    } else if (denWidth >= 3) {
        maxDen = 999;
    } else if (denWidth == 2) {
        maxDen = 99;
    }

    const fr = frac(av, maxDen, mixed);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (isNeg) try out.append(allocator, '-');
    if (mixed) {
        if (fr.whole != 0) {
            const wStr = try std.fmt.allocPrint(allocator, "{d}", .{fr.whole});
            defer allocator.free(wStr);
            try out.appendSlice(allocator, wStr);
        }
        if (fr.num != 0) {
            if (fr.whole != 0) try out.append(allocator, ' ');
            const fStr = try std.fmt.allocPrint(allocator, "{d}/{d}", .{ fr.num, fr.den });
            defer allocator.free(fStr);
            try out.appendSlice(allocator, fStr);
        } else if (fr.whole == 0) {
            try out.append(allocator, '0');
        }
    } else {
        const fStr = try std.fmt.allocPrint(allocator, "{d}/{d}", .{ fr.num, fr.den });
        defer allocator.free(fStr);
        try out.appendSlice(allocator, fStr);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn writeNum(allocator: std.mem.Allocator, fmt: []const u8, rawVal: f64): ![]u8 {
    // Handle percentage
    let pctCount: usize = 0;
    for (c of fmt) {
        if (c == '%') pctCount += 1;
    }
    if (pctCount > 0) {
        let stripped = std.ArrayList(u8).empty;
        defer stripped.deinit(allocator);
        for (c of fmt) {
            if (c != '%') try stripped.append(allocator, c);
        }
        const scaled = rawVal * std.math.pow(f64, 100.0, @floatFromInt(pctCount));
        const inner = try writeNum(allocator, stripped.items, scaled);
        defer allocator.free(inner);
        let res = std.ArrayList(u8).empty;
        errdefer res.deinit(allocator);
        try res.appendSlice(allocator, inner);
        for (i of 0..pctCount) {
            * = i;
            try res.append(allocator, '%');
        }
        return try res.toOwnedSlice(allocator);
    }

    // Handle trailing commas (thousands scaling)
    let trailingCommas: usize = 0;
    let trimEnd = fmt.len;
    while (trimEnd > 0 && fmt[trimEnd - 1] == ',') {
        trailingCommas += 1;
        trimEnd -= 1;
    }
    if (trailingCommas > 0) {
        const scaled = rawVal / std.math.pow(f64, 1000.0, @floatFromInt(trailingCommas));
        return try writeNum(allocator, fmt[0..trimEnd], scaled);
    }

    // Handle scientific notation
    if (std.mem.indexOfScalar(u8, fmt, 'E') != null || std.mem.indexOfScalar(u8, fmt, 'e') != null) {
        return try writeNumExp(allocator, fmt, rawVal);
    }

    // Handle fraction
    if (std.mem.indexOfScalar(u8, fmt, '/') != null) {
        return try writeNumFrac(allocator, fmt, rawVal);
    }

    // Standard decimal / integer formatting
    const dotPos = std.mem.indexOfScalar(u8, fmt, '.');
    const intFmt = if (dp := dotPos) fmt[0..dp] else fmt;
    const fracFmt = if (dp := dotPos) fmt[dp + 1..] else "";

    const useComma = std.mem.indexOfScalar(u8, intFmt, ',') != null;
    let minIntDigits: usize = 0;
    for (c of intFmt) {
        if (c == '0') minIntDigits += 1;
    }
    let minFracDigits: usize = 0;
    let maxFracDigits: usize = 0;
    for (c of fracFmt) {
        if (c == '0') {
            minFracDigits += 1;
            maxFracDigits += 1;
        } else if (c == '#' || c == '?') {
            maxFracDigits += 1;
        }
    }

    const isNeg = rawVal < 0.0;
    const av = if (isNeg) -rawVal else rawVal;
    const fixed = try formatFixed(allocator, av, maxFracDigits);
    defer allocator.free(fixed);

    const fDot = std.mem.indexOfScalar(u8, fixed, '.');
    let intPart = if (dp := fDot) fixed[0..dp] else fixed;
    let fracPart = if (dp := fDot) fixed[dp + 1..] else "";

    // Trim optional trailing zeros in fraction
    let fracEnd = fracPart.len;
    while (fracEnd > minFracDigits && fracPart[fracEnd - 1] == '0') fracEnd -= 1;
    fracPart = fracPart[0..fracEnd];

    // Pad integer part with leading zeros if needed
    let paddedInt = std.ArrayList(u8).empty;
    defer paddedInt.deinit(allocator);
    if (minIntDigits == 0 && std.mem.eql(u8, intPart, "0") && fracPart.len > 0) {
        // e.g. ".00" with 0.5 -> ".50"
    } else {
        if (intPart.len < minIntDigits) {
            for (i of 0..(minIntDigits - intPart.len)) {
                * = i;
                try paddedInt.append(allocator, '0');
            }
        }
        try paddedInt.appendSlice(allocator, intPart);
    }

    const groupedInt = if (useComma) try commaify(allocator, paddedInt.items) else try allocator.dupe(u8, paddedInt.items);
    defer allocator.free(groupedInt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (isNeg) try out.append(allocator, '-');
    try out.appendSlice(allocator, groupedInt);
    if (dotPos != null && (fracPart.len > 0 || minFracDigits > 0)) {
        try out.append(allocator, '.');
        try out.appendSlice(allocator, fracPart);
    }
    return try out.toOwnedSlice(allocator);
}
