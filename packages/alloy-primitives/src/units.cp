// Ethereum currency unit conversion: `Unit`, `ParseUnits`, `parseUnits`, `parseEther`, `formatUnits`, `formatEther`
// Ported from alloy-primitives/src/utils/units.rs
const std = @import("std");
import { AlloyErr, UnitsError } from "./errors.cp";
import { U256 } from "./uint256.cp";
import { I256, Sign } from "./signed.cp";

pub const MAX_UNIT_DECIMALS: u8 = 77;

pub enum DecimalSeparator {
    Dot,
    Comma,

    pub fn asChar(): u8 {
        return switch (_) {
            .Dot => '.',
            .Comma => ',',
        };
    }
}

pub struct Unit {
    pub decimals: u8;

    pub const WEI: Unit = Unit{ decimals: 0 };
    pub const KWEI: Unit = Unit{ decimals: 3 };
    pub const MWEI: Unit = Unit{ decimals: 6 };
    pub const GWEI: Unit = Unit{ decimals: 9 };
    pub const SZABO: Unit = Unit{ decimals: 12 };
    pub const FINNEY: Unit = Unit{ decimals: 15 };
    pub const ETHER: Unit = Unit{ decimals: 18 };

    pub static fn fromDecimals(exp: u8): !Unit {
        if (exp > MAX_UNIT_DECIMALS) {
            return AlloyErr.UnitOverflow;
        }
        return Unit{ decimals: exp };
    }

    pub static fn fromName(unit_name: string): !Unit {
        if (eqAsciiIgnoreCase(unit_name, "wei")) { return Unit.WEI; }
        if (eqAsciiIgnoreCase(unit_name, "kwei") || eqAsciiIgnoreCase(unit_name, "babbage") || eqAsciiIgnoreCase(unit_name, "femtoether")) {
            return Unit.KWEI;
        }
        if (eqAsciiIgnoreCase(unit_name, "mwei") || eqAsciiIgnoreCase(unit_name, "lovelace") || eqAsciiIgnoreCase(unit_name, "picoether")) {
            return Unit.MWEI;
        }
        if (eqAsciiIgnoreCase(unit_name, "gwei") || eqAsciiIgnoreCase(unit_name, "shannon") || eqAsciiIgnoreCase(unit_name, "nanoether") || eqAsciiIgnoreCase(unit_name, "nano")) {
            return Unit.GWEI;
        }
        if (eqAsciiIgnoreCase(unit_name, "szabo") || eqAsciiIgnoreCase(unit_name, "microether") || eqAsciiIgnoreCase(unit_name, "micro")) {
            return Unit.SZABO;
        }
        if (eqAsciiIgnoreCase(unit_name, "finney") || eqAsciiIgnoreCase(unit_name, "milliether") || eqAsciiIgnoreCase(unit_name, "milli")) {
            return Unit.FINNEY;
        }
        if (eqAsciiIgnoreCase(unit_name, "ether") || eqAsciiIgnoreCase(unit_name, "eth")) {
            return Unit.ETHER;
        }
        return AlloyErr.InvalidUnitName;
    }

    pub fn getDecimals(): u8 {
        return _.decimals;
    }

    pub fn wei(): U256 {
        return U256.pow10(_.decimals) catch unreachable;
    }

    pub fn weiConst(): U256 {
        return _.wei();
    }

    pub fn name(): string {
        return switch (_.decimals) {
            0 => "wei",
            3 => "kwei",
            6 => "mwei",
            9 => "gwei",
            12 => "szabo",
            15 => "finney",
            18 => "ether",
            else => "custom",
        };
    }

    pub fn eql(other: Unit): bool {
        return _.decimals == other.decimals;
    }
}

pub enum ParseUnitsKind {
    Unsigned,
    Signed,
}

pub struct ParseUnits {
    pub kind: ParseUnitsKind;
    pub unsigned_val: U256 = U256.ZERO;
    pub signed_val: I256 = I256.ZERO;

    pub static fn fromU256(v: U256): ParseUnits {
        return ParseUnits{ kind: .Unsigned, unsigned_val: v };
    }

    pub static fn fromI256(v: I256): ParseUnits {
        return ParseUnits{ kind: .Signed, signed_val: v };
    }

    pub static fn fromU64(v: u64): ParseUnits {
        return ParseUnits.fromU256(U256.fromU64(v));
    }

    pub static fn fromI64(v: i64): ParseUnits {
        return ParseUnits.fromI256(I256.fromI64(v));
    }

    pub fn isSigned(): bool {
        return _.kind == .Signed;
    }

    pub fn toU256(): !U256 {
        return switch (_.kind) {
            .Unsigned => _.unsigned_val,
            .Signed => _.signed_val.tryToU256(),
        };
    }

    pub fn toI256(): !I256 {
        return switch (_.kind) {
            .Unsigned => I256.tryFromU256(_.unsigned_val),
            .Signed => _.signed_val,
        };
    }

    // Parse a decimal string like "1.5", "-0.001", "100", "15.230001000000000000" scaled by 10^unit.decimals
    pub static fn parse(amount: string, unit: Unit): !ParseUnits {
        if (amount.len == 0) {
            return AlloyErr.EmptyInput;
        }
        let is_neg = false;
        let s = amount;
        if (s[0] == '-') {
            is_neg = true;
            s = s[1..];
        } else if (s[0] == '+') {
            s = s[1..];
        }
        if (s.len == 0) {
            return AlloyErr.EmptyInput;
        }

        // Split integer and fractional parts
        let dot_idx: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '.') {
                if (dot_idx != null) {
                    return AlloyErr.InvalidDigit;
                }
                dot_idx = i;
            } else if (s[i] < '0' || s[i] > '9') {
                return AlloyErr.InvalidDigit;
            }
            i += 1;
        }

        const decimals = unit.decimals as usize;
        let int_part: string = s;
        let frac_part: string = "";
        if (di := dot_idx) {
            int_part = s[0..di];
            frac_part = s[(di + 1)..];
        }

        if (int_part.len == 0 && frac_part.len == 0) {
            return AlloyErr.EmptyInput;
        }

        // Trim trailing zeros from fractional part before checking precision
        let eff_frac_len = frac_part.len;
        while (eff_frac_len > 0 && frac_part[eff_frac_len - 1] == '0') {
            eff_frac_len -= 1;
        }
        if (eff_frac_len > decimals) {
            // Precision exceeds unit decimals
            if (decimals == 0) {
                return AlloyErr.UnitOverflow;
            }
            // Truncate excess precision if matching alloy's parse_units? Alloy rejects fractional wei when decimals==0 and truncates or errors.
            // Let's follow alloy-primitives: reject if eff_frac_len > decimals when decimals == 0, else truncate/pad to decimals.
            eff_frac_len = decimals;
        }

        let acc = U256.ZERO;
        const ten = U256.fromU64(10);
        // Parse integer part
        i = 0;
        while (i < int_part.len) {
            const d = (int_part[i] - '0') as u64;
            acc = acc.checkedMul(ten) orelse return AlloyErr.Overflow;
            acc = acc.checkedAdd(U256.fromU64(d)) orelse return AlloyErr.Overflow;
            i += 1;
        }
        // Scale by 10^decimals while incorporating fractional digits
        let f_idx: usize = 0;
        while (f_idx < decimals) {
            acc = acc.checkedMul(ten) orelse return AlloyErr.Overflow;
            if (f_idx < eff_frac_len) {
                const d = (frac_part[f_idx] - '0') as u64;
                acc = acc.checkedAdd(U256.fromU64(d)) orelse return AlloyErr.Overflow;
            }
            f_idx += 1;
        }

        if (is_neg) {
            const signed_v = I256.checkedFromSignAndAbs(.Negative, acc) orelse return AlloyErr.Overflow;
            return ParseUnits.fromI256(signed_v);
        }
        return ParseUnits.fromU256(acc);
    }

    pub fn formatUnitsWith(alloc: std.mem.Allocator, unit: Unit, sep: DecimalSeparator): ![]u8 {
        let is_neg = false;
        let mag = U256.ZERO;
        switch (_.kind) {
            .Unsigned => {
                mag = _.unsigned_val;
            },
            .Signed => {
                const sa = _.signed_val.intoSignAndAbs();
                is_neg = sa.sign == .Negative && !sa.abs.isZero();
                mag = sa.abs;
            },
        }
        const digits = mag.toDecString(alloc)?;
        defer { unsafe { alloc.free(digits); } }
        const decimals = unit.decimals as usize;

        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        if (is_neg) {
            out.append(alloc, '-')?;
        }
        if (decimals == 0) {
            out.appendSlice(alloc, digits)?;
            return out.toOwnedSlice(alloc);
        }
        if (digits.len <= decimals) {
            out.append(alloc, '0')?;
            out.append(alloc, sep.asChar())?;
            const zeros = decimals - digits.len;
            out.appendNTimes(alloc, '0', zeros)?;
            out.appendSlice(alloc, digits)?;
        } else {
            const split_at = digits.len - decimals;
            out.appendSlice(alloc, digits[0..split_at])?;
            out.append(alloc, sep.asChar())?;
            out.appendSlice(alloc, digits[split_at..])?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn formatUnits(alloc: std.mem.Allocator, unit: Unit): ![]u8 {
        return _.formatUnitsWith(alloc, unit, .Dot);
    }
}

pub fn parseUnits(amount: string, unit: Unit): !ParseUnits {
    return ParseUnits.parse(amount, unit);
}

pub fn parseUnitsByName(amount: string, unit_name: string): !ParseUnits {
    const u = Unit.fromName(unit_name)?;
    return ParseUnits.parse(amount, u);
}

pub fn parseEther(eth: string): !U256 {
    const pu = ParseUnits.parse(eth, Unit.ETHER)?;
    return pu.toU256();
}

pub fn parseGwei(gwei: string): !U256 {
    const pu = ParseUnits.parse(gwei, Unit.GWEI)?;
    return pu.toU256();
}

pub fn formatUnits(alloc: std.mem.Allocator, amount: U256, unit: Unit): ![]u8 {
    return ParseUnits.fromU256(amount).formatUnits(alloc, unit);
}

pub fn formatSignedUnits(alloc: std.mem.Allocator, amount: I256, unit: Unit): ![]u8 {
    return ParseUnits.fromI256(amount).formatUnits(alloc, unit);
}

pub fn formatEther(alloc: std.mem.Allocator, wei: U256): ![]u8 {
    return ParseUnits.fromU256(wei).formatUnits(alloc, Unit.ETHER);
}

pub fn formatGwei(alloc: std.mem.Allocator, wei: U256): ![]u8 {
    return ParseUnits.fromU256(wei).formatUnits(alloc, Unit.GWEI);
}

fn eqAsciiIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') { ca += 32; }
        if (cb >= 'A' && cb <= 'Z') { cb += 32; }
        if (ca != cb) { return false; }
        i += 1;
    }
    return true;
}
