// Source: npm/unique-string@3.0.0 (https://github.com/sindresorhus/unique-string, MIT) | Upstream LOC: 5 -> CP LOC: 5 (100.0%)
import { randomBytes, bytesToHex } from "cap:crypto";
pub fn uniqueString(): string {
    return bytesToHex(randomBytes(16));
}
