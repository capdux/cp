const std = @import("std");
import {
    REGEXP_ONLY_DIGITS,
    REGEXP_ONLY_CHARS,
    REGEXP_ONLY_DIGITS_AND_CHARS,
    matchesRegexPattern,
    OTPInput,
    OTPInputOptions,
    LayoutElement,
    LayoutChain,
    availableBadgeSpace,
    computeBadgeProbePoint,
    PWM_BADGE_SPACE_WIDTH_PX,
} from "input-otp";

fn stripHyphens(input: []const u8, out: []u8): usize {
    let n: usize = 0;
    for (c of input) {
        if (c != '-' && c != ' ' && n < out.len) {
            out[n] = c;
            n += 1;
        }
    }
    return n;
}

pub fn main(): !void {
    // 1. Pattern matching
    if (!matchesRegexPattern(REGEXP_ONLY_DIGITS, "123456")) return error.DigitsPass;
    if (matchesRegexPattern(REGEXP_ONLY_DIGITS, "12a456")) return error.DigitsFail;
    if (!matchesRegexPattern(REGEXP_ONLY_CHARS, "AbCdEf")) return error.CharsPass;
    if (matchesRegexPattern(REGEXP_ONLY_CHARS, "Ab3")) return error.CharsFail;
    if (!matchesRegexPattern(REGEXP_ONLY_DIGITS_AND_CHARS, "A1b2C3")) return error.AlnumPass;
    if (matchesRegexPattern(REGEXP_ONLY_DIGITS_AND_CHARS, "A1-2")) return error.AlnumFail;
    if (!matchesRegexPattern("^[0-9A-F]+$", "DEADBEEF")) return error.HexPass;
    if (matchesRegexPattern("^[0-9A-F]+$", "DEADBEG")) return error.HexFail;

    // 2. OTPInput lifecycle: focus, change, completion, slots, placeholder
    let otp = OTPInput.init(OTPInputOptions{
        maxLength: 6,
        pattern: REGEXP_ONLY_DIGITS,
        placeholder: "000000",
    });

    // Empty state shows placeholder chars
    let rp0 = otp.computeRenderProps();
    if (rp0.slotCount != 6) return error.BadSlotCount;
    if (rp0.slots[0].placeholderChar.? != '0') return error.BadPlaceholder;
    if (rp0.slots[0].char != null) return error.ExpectedNullChar;

    // Focus highlights slot 0 with fake caret
    otp.handleFocus();
    let rp1 = otp.computeRenderProps();
    if (!rp1.isFocused) return error.ExpectedFocused;
    if (!rp1.slots[0].isActive || !rp1.slots[0].hasFakeCaret) return error.ExpectedCaretSlot0;

    // Invalid input rejected
    if (otp.handleChange("12ab")) return error.ExpectedReject;
    if (otp.value().len != 0) return error.ExpectedStillEmpty;

    // Valid partial input
    if (!otp.handleChange("123")) return error.ExpectedAccept;
    if (!std.mem.eql(u8, otp.value(), "123")) return error.BadValue123;
    if (otp.completeCount != 0) return error.UnexpectedComplete;

    // Slots reflect typed chars & placeholder hidden once value non-empty
    let rp2 = otp.computeRenderProps();
    if (rp2.slots[0].char.? != '1' || rp2.slots[2].char.? != '3') return error.BadSlotChars;
    if (rp2.slots[3].placeholderChar != null) return error.ExpectedNoPlaceholder;
    if (!rp2.slots[3].isActive || !rp2.slots[3].hasFakeCaret) return error.ExpectedCaretSlot3;

    // Completing triggers completeCount
    if (!otp.handleChange("12345678")) return error.ExpectedClampAccept;
    if (!std.mem.eql(u8, otp.value(), "123456")) return error.BadClampedVal;
    if (otp.completeCount != 1) return error.ExpectedCompleteOnce;

    // 3. Selection mirroring: caret at maxLength -> [5, 6] backward
    otp.setSelectionRange(6, 6, .none);
    otp.onDocumentSelectionChange();
    if (otp.mirrorSelectionStart.? != 5 || otp.mirrorSelectionEnd.? != 6) return error.BadEndMirror;
    if (otp.prevSelection.direction != .backward) return error.BadEndDir;

    // Caret at 0 -> [0, 1] forward
    otp.setSelectionRange(0, 0, .none);
    otp.onDocumentSelectionChange();
    if (otp.mirrorSelectionStart.? != 0 || otp.mirrorSelectionEnd.? != 1) return error.BadStartMirror;
    if (otp.prevSelection.direction != .forward) return error.BadStartDir;

    // Middle caret moving forward vs backward
    otp.setSelectionRange(2, 2, .none);
    otp.onDocumentSelectionChange();
    if (otp.mirrorSelectionStart.? != 2 || otp.mirrorSelectionEnd.? != 3) return error.BadMidForward;

    otp.setSelectionRange(1, 1, .none);
    otp.onDocumentSelectionChange();
    if (otp.mirrorSelectionStart.? != 0 || otp.mirrorSelectionEnd.? != 1) return error.BadMidBackward;

    // 4. Paste with pasteTransformer
    let otpPaste = OTPInput.init(OTPInputOptions{
        maxLength: 6,
        pattern: REGEXP_ONLY_DIGITS,
        pasteTransformer: stripHyphens,
    });
    otpPaste.handleFocus();
    if (!otpPaste.handlePaste("987-654")) return error.ExpectedPasteOk;
    if (!std.mem.eql(u8, otpPaste.value(), "987654")) return error.BadPastedVal;
    if (otpPaste.completeCount != 1) return error.ExpectedPasteComplete;

    // 5. PWM badge space calculation & width push
    const container = LayoutElement.init(1, 100.0, 200.0, 240.0, 48.0, .visible);
    let chain = LayoutChain.init(container, 1024.0);
    if (@abs(availableBadgeSpace(&chain) - 684.0) > 1e-6) return error.BadViewportSpace;
    const probe = computeBadgeProbePoint(container);
    if (@abs(probe.x - 322.0) > 1e-6 || @abs(probe.y - 224.0) > 1e-6) return error.BadProbePoint;

    // Detected password manager -> triggers push when space >= 40px
    chain.detectedManagerCount = 1;
    otpPaste.tickPWMBadge(0, &chain);
    if (!otpPaste.pwmb.willPushPWMBadge()) return error.ExpectedPushBadge;
    const style = otpPaste.computeInputStyle();
    if (!std.mem.eql(u8, style.width, "calc(100% + 40px)")) return error.BadPushedWidth;
    if (style.clipPath == null) return error.ExpectedClipPath;

    // Constraining ancestor clips space below 40px
    let narrowChain = LayoutChain.init(container, 1024.0);
    narrowChain.pushAncestor(LayoutElement.init(2, 100.0, 200.0, 260.0, 48.0, .hidden));
    if (availableBadgeSpace(&narrowChain) >= PWM_BADGE_SPACE_WIDTH_PX) return error.ExpectedTightSpace;

    // 6. Stylesheet rules & hover/blur
    const rules = otpPaste.buildStyleSheetRules();
    if (rules.count != 5) return error.BadRuleCount;
    otpPaste.handleMouseOver();
    if (!otpPaste.computeRenderProps().isHovering) return error.ExpectedHover;
    otpPaste.handleBlur();
    if (otpPaste.computeRenderProps().isFocused) return error.ExpectedBlurred;
}
