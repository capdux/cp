// Source: npm/has-ansi@6.0.2 (https://github.com/chalk/has-ansi, MIT) | Upstream LOC: 7 -> CP LOC: 7 (100.0%)
import { hasAnsi as capHasAnsi, hasOsc8 } from "cap:ansi";

/// Check whether a string contains any ANSI escape codes (CSI, OSC, SGR, ESC, C1 CSI).
pub fn hasAnsi(input: []const u8): bool {
    return capHasAnsi(input) || hasOsc8(input);
}
