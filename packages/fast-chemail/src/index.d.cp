// Type definitions for CP

import { findByte } from "cap:ascii";
import { Check, checkAsciiPrintable } from "ascii-utils";
import { ParseError } from "./errors.cp";
export fn isLocalAtomSpecial(b: u8): bool;
export fn isLetDig(b: u8): bool;
export fn isValidEmail(address: &[]u8): bool;
export fn is_valid_email(address: &[]u8): bool;
export fn parseEmail(address: &[]u8): ParseError?;
export fn parse_email(address: &[]u8): ParseError?;
