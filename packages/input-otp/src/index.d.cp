// Type definitions for CP

export fn isAsciiDigit(c: u8): bool;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiAlnum(c: u8): bool;
export fn matchesCharClass(cls: &[]u8, c: u8): bool;
export fn matchesRegexPattern(pattern: &[]u8, value: &[]u8): bool;
import { PushPasswordManagerStrategy, MAX_ANCESTOR_BOXES } from "./types";
export fn availableBadgeSpace(chain: &LayoutChain): f64;
export fn computeBadgeProbePoint(container: LayoutElement): BadgeProbePoint;
import { MAX_OTP_LENGTH, TextAlign, SelectionDirection, InputMode, PushPasswordManagerStrategy, SlotProps, RenderProps, RootStyleSnapshot, InputStyleSnapshot, AUTOFILL_STYLES, NOSCRIPT_CSS_FALLBACK, SYNC_TIMEOUT_DELAYS_MS } from "./types";
import { PatternMatcher } from "./regexp";
import { PWMBadgeTracker, PWM_BADGE_SPACE_WIDTH, LayoutChain } from "./pwm_badge";
