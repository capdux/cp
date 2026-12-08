const std = @import("std");
import {
    MAX_OTP_LENGTH,
    TextAlign,
    SelectionDirection,
    InputMode,
    PushPasswordManagerStrategy,
    SlotProps,
    RenderProps,
    RootStyleSnapshot,
    InputStyleSnapshot,
    AUTOFILL_STYLES,
    NOSCRIPT_CSS_FALLBACK,
    SYNC_TIMEOUT_DELAYS_MS,
} from "./types";
import { PatternMatcher } from "./regexp";
import { PWMBadgeTracker, PWM_BADGE_SPACE_WIDTH, LayoutChain } from "./pwm_badge";

pub const PasteTransformFn = *const fn ([]const u8, []u8) usize;
pub const OnChangeFn = *const fn ([]const u8) void;
pub const OnCompleteFn = *const fn ([]const u8) void;

pub const OTPInputOptions = struct {
    pub maxLength: usize = 6,
    pub defaultValue: []const u8 = "",
    pub textAlign: TextAlign = .left,
    pub pattern: []const u8 = "",
    pub placeholder: []const u8 = "",
    pub inputMode: InputMode = .numeric,
    pub pushPasswordManagerStrategy: PushPasswordManagerStrategy = .increase_width,
    pub disabled: bool = false,
    pub isIOS: bool = false,
    pub autoComplete: []const u8 = "one-time-code",
    pub spellCheck: bool = false,
    pub containerClassName: []const u8 = "",
    pub noScriptCSSFallback: ([]const u8)? = NOSCRIPT_CSS_FALLBACK,
    pub nonce: ([]const u8)? = null,
    pub pasteTransformer: PasteTransformFn? = null,
    pub onChange: OnChangeFn? = null,
    pub onComplete: OnCompleteFn? = null,
};

pub const SelectionState = struct {
    pub start: usize?,
    pub end: usize?,
    pub direction: SelectionDirection,

    pub static fn empty(): SelectionState {
        return SelectionState{ start: null, end: null, direction: .none };
    }
};

pub const StyleSheetRules = struct {
    pub rules: [5][]const u8,
    pub count: usize,
    pub styleId: []const u8,
    pub nonce: ([]const u8)?,
};

pub const OTPInput = struct {
    pub maxLength: usize,
    pub textAlign: TextAlign,
    pub matcher: PatternMatcher,
    pub placeholderBuf: [MAX_OTP_LENGTH]u8,
    pub placeholderLen: usize,
    pub inputMode: InputMode,
    pub disabled: bool,
    pub isIOS: bool,
    pub autoComplete: []const u8,
    pub spellCheck: bool,
    pub containerClassName: []const u8,
    pub noScriptCSSFallback: ([]const u8)?,
    pub nonce: ([]const u8)?,
    pub pasteTransformer: PasteTransformFn?,
    pub onChangeCb: OnChangeFn?,
    pub onCompleteCb: OnCompleteFn?,

    pub valueBuf: [MAX_OTP_LENGTH]u8,
    pub valueLen: usize,
    pub prevValueBuf: [MAX_OTP_LENGTH]u8,
    pub prevValueLen: usize,
    pub hasPrevValue: bool,

    pub selectionStart: usize?,
    pub selectionEnd: usize?,
    pub selectionDirection: SelectionDirection,
    pub prevSelection: SelectionState,

    pub mirrorSelectionStart: usize?,
    pub mirrorSelectionEnd: usize?,
    pub isFocused: bool,
    pub isHoveringInput: bool,
    pub isActiveElement: bool,
    pub rootHeightPx: u32,
    pub completeCount: usize,
    pub changeCount: usize,
    pub selectionChangeDispatches: usize,
    pub pwmb: PWMBadgeTracker,

    pub static fn init(opts: OTPInputOptions): OTPInput {
        const clampedMax = if (opts.maxLength == 0) 1 else if (opts.maxLength > MAX_OTP_LENGTH) MAX_OTP_LENGTH else opts.maxLength;
        let inp = OTPInput{
            maxLength: clampedMax,
            textAlign: opts.textAlign,
            matcher: PatternMatcher.fromPattern(opts.pattern),
            placeholderBuf: undefined,
            placeholderLen: 0,
            inputMode: opts.inputMode,
            disabled: opts.disabled,
            isIOS: opts.isIOS,
            autoComplete: if (opts.autoComplete.len > 0) opts.autoComplete else "one-time-code",
            spellCheck: opts.spellCheck,
            containerClassName: opts.containerClassName,
            noScriptCSSFallback: opts.noScriptCSSFallback,
            nonce: opts.nonce,
            pasteTransformer: opts.pasteTransformer,
            onChangeCb: opts.onChange,
            onCompleteCb: opts.onComplete,
            valueBuf: undefined,
            valueLen: 0,
            prevValueBuf: undefined,
            prevValueLen: 0,
            hasPrevValue: false,
            selectionStart: 0,
            selectionEnd: 0,
            selectionDirection: .none,
            prevSelection: SelectionState.empty(),
            mirrorSelectionStart: null,
            mirrorSelectionEnd: null,
            isFocused: false,
            isHoveringInput: false,
            isActiveElement: false,
            rootHeightPx: 16,
            completeCount: 0,
            changeCount: 0,
            selectionChangeDispatches: 0,
            pwmb: PWMBadgeTracker.init(opts.pushPasswordManagerStrategy),
        };
        const pLen = @min(opts.placeholder.len, clampedMax);
        if (pLen > 0) {
            @memcpy(inp.placeholderBuf[0..pLen], opts.placeholder[0..pLen]);
            inp.placeholderLen = pLen;
        }
        const dLen = @min(opts.defaultValue.len, clampedMax);
        if (dLen > 0) {
            @memcpy(inp.valueBuf[0..dLen], opts.defaultValue[0..dLen]);
            inp.valueLen = dLen;
            inp.selectionStart = dLen;
            inp.selectionEnd = dLen;
        }
        inp.prevSelection = SelectionState{
            start: inp.selectionStart,
            end: inp.selectionEnd,
            direction: inp.selectionDirection,
        };
        return inp;
    }

    pub fn value(): []const u8 {
        return _.valueBuf[0.._.valueLen];
    }

    pub fn previousValue(): ([]const u8)? {
        if (!_.hasPrevValue) return null;
        return _.prevValueBuf[0.._.prevValueLen];
    }

    pub fn placeholder(): []const u8 {
        return _.placeholderBuf[0.._.placeholderLen];
    }

    fn commitValue(*_, nextVal: []const u8) {
        const oldLen = _.valueLen;
        if (oldLen > 0) {
            @memcpy(_.prevValueBuf[0..oldLen], _.valueBuf[0..oldLen]);
        }
        _.prevValueLen = oldLen;
        _.hasPrevValue = true;

        const nextLen = @min(nextVal.len, _.maxLength);
        if (nextLen > 0) {
            @memcpy(_.valueBuf[0..nextLen], nextVal[0..nextLen]);
        }
        _.valueLen = nextLen;
        _.changeCount += 1;

        if (cb := _.onChangeCb) {
            cb(_.value());
        }

        const changed = (nextLen != oldLen) || !std.mem.eql(u8, _.valueBuf[0..nextLen], _.prevValueBuf[0..oldLen]);
        if (changed && oldLen < _.maxLength && nextLen == _.maxLength) {
            _.completeCount += 1;
            if (completeCb := _.onCompleteCb) {
                completeCb(_.value());
            }
        }
    }

    pub fn setSelectionRange(*_, start: usize, end: usize, dir: SelectionDirection) {
        const s = @min(start, _.valueLen);
        const e = @min(end, _.valueLen);
        _.selectionStart = s;
        _.selectionEnd = e;
        _.selectionDirection = dir;
    }

    pub fn onDocumentSelectionChange(*_) {
        if (!_.isActiveElement) {
            _.mirrorSelectionStart = null;
            _.mirrorSelectionEnd = null;
            return;
        }

        const _s = _.selectionStart;
        const _e = _.selectionEnd;
        const _dir = _.selectionDirection;
        const _ml = _.maxLength;
        const _valLen = _.valueLen;
        const _prev = _.prevSelection;

        let hasStart = false;
        let hasEnd = false;
        let start: usize = 0;
        let end: usize = 0;
        let directionOpt: SelectionDirection? = null;

        if (_valLen != 0 && _s != null && _e != null) {
            const sv = _s.?;
            const ev = _e.?;
            const isSingleCaret = sv == ev;
            const isInsertMode = sv == _valLen && _valLen < _ml;

            if (isSingleCaret && !isInsertMode) {
                const c = sv;
                if (c == 0) {
                    start = 0;
                    end = 1;
                    hasStart = true;
                    hasEnd = true;
                    directionOpt = .forward;
                } else if (c == _ml) {
                    start = c - 1;
                    end = c;
                    hasStart = true;
                    hasEnd = true;
                    directionOpt = .backward;
                } else if (_ml > 1 && _valLen > 1) {
                    let offset: isize = 0;
                    if (_prev.start != null && _prev.end != null) {
                        const ps = _prev.start.?;
                        const pe = _prev.end.?;
                        const computedDir: SelectionDirection = if (c < pe) .backward else .forward;
                        directionOpt = computedDir;
                        const wasPreviouslyInserting = (ps == pe) && (ps < _ml);
                        if (computedDir == .backward && !wasPreviouslyInserting) {
                            offset = -1;
                        }
                    }
                    const base: isize = @as(isize, @intCast(c)) + offset;
                    const clampedStart: usize = if (base < 0) 0 else @as(usize, @intCast(base));
                    start = clampedStart;
                    end = clampedStart + 1;
                    hasStart = true;
                    hasEnd = true;
                }
            }

            if (hasStart && hasEnd && start != end) {
                _.setSelectionRange(start, end, directionOpt ?? .none);
            }
        }

        const finalS: usize? = if (hasStart) start else _s;
        const finalE: usize? = if (hasEnd) end else _e;
        const finalDir: SelectionDirection = directionOpt ?? _dir;
        _.mirrorSelectionStart = finalS;
        _.mirrorSelectionEnd = finalE;
        _.prevSelection = SelectionState{
            start: finalS,
            end: finalE,
            direction: finalDir,
        };
    }

    pub fn handleChange(*_, rawValue: []const u8): bool {
        const slicedLen = @min(rawValue.len, _.maxLength);
        const newValue = rawValue[0..slicedLen];
        if (newValue.len > 0 && !_.matcher.testValue(newValue)) {
            return false;
        }
        const maybeHasDeleted = _.hasPrevValue && newValue.len < _.valueLen;
        _.commitValue(newValue);
        const cursor = newValue.len;
        _.selectionStart = cursor;
        _.selectionEnd = cursor;
        if (maybeHasDeleted) {
            _.selectionChangeDispatches += 1;
            _.onDocumentSelectionChange();
        } else if (_.isActiveElement) {
            _.onDocumentSelectionChange();
        }
        return true;
    }

    pub fn handleFocus(*_) {
        _.isActiveElement = true;
        const start = @min(_.valueLen, _.maxLength - 1);
        const end = _.valueLen;
        _.setSelectionRange(start, end, .none);
        _.mirrorSelectionStart = start;
        _.mirrorSelectionEnd = end;
        _.prevSelection = SelectionState{ start: start, end: end, direction: .none };
        _.isFocused = true;
    }

    pub fn handleBlur(*_) {
        _.isFocused = false;
        _.isActiveElement = false;
        _.mirrorSelectionStart = null;
        _.mirrorSelectionEnd = null;
    }

    pub fn handleMouseOver(*_) {
        _.isHoveringInput = true;
    }

    pub fn handleMouseLeave(*_) {
        _.isHoveringInput = false;
    }

    pub fn handlePaste(*_, pastedText: []const u8): bool {
        if (_.pasteTransformer == null && !_.isIOS) {
            // Standard non-iOS paste without transformer delegates to normal change
            return _.handleChange(pastedText);
        }

        let transformedBuf: [MAX_OTP_LENGTH * 2]u8 = undefined;
        let content: []const u8 = pastedText;
        if (tf := _.pasteTransformer) {
            const n = tf(pastedText, &transformedBuf);
            content = transformedBuf[0..n];
        }

        const s = _.selectionStart ?? _.valueLen;
        const e = _.selectionEnd ?? _.valueLen;
        const isReplacing = s != e;

        let combined: [MAX_OTP_LENGTH * 4]u8 = undefined;
        let pos: usize = 0;

        const prefixLen = @min(s, _.valueLen);
        if (prefixLen > 0) {
            @memcpy(combined[pos..(pos + prefixLen)], _.valueBuf[0..prefixLen]);
            pos += prefixLen;
        }
        const cLen = @min(content.len, combined.len - pos);
        if (cLen > 0) {
            @memcpy(combined[pos..(pos + cLen)], content[0..cLen]);
            pos += cLen;
        }
        const suffixStart = if (isReplacing) @min(e, _.valueLen) else prefixLen;
        if (suffixStart < _.valueLen) {
            const suffixLen = @min(_.valueLen - suffixStart, combined.len - pos);
            @memcpy(combined[pos..(pos + suffixLen)], _.valueBuf[suffixStart..(suffixStart + suffixLen)]);
            pos += suffixLen;
        }

        const finalLen = @min(pos, _.maxLength);
        const newValue = combined[0..finalLen];
        if (newValue.len > 0 && !_.matcher.testValue(newValue)) {
            return false;
        }

        _.commitValue(newValue);
        const nextStart = @min(newValue.len, _.maxLength - 1);
        const nextEnd = newValue.len;
        _.setSelectionRange(nextStart, nextEnd, .none);
        _.mirrorSelectionStart = nextStart;
        _.mirrorSelectionEnd = nextEnd;
        _.prevSelection = SelectionState{ start: nextStart, end: nextEnd, direction: .none };
        return true;
    }

    pub fn syncSelectionAfterTimeouts(*_) {
        for (delay of SYNC_TIMEOUT_DELAYS_MS) {
            * = delay;
            if (_.selectionStart != null && _.selectionEnd != null) {
                _.mirrorSelectionStart = _.selectionStart;
                _.mirrorSelectionEnd = _.selectionEnd;
                _.prevSelection = SelectionState{
                    start: _.selectionStart,
                    end: _.selectionEnd,
                    direction: _.selectionDirection,
                };
            }
        }
    }

    pub fn updateRootHeight(*_, heightPx: u32) {
        _.rootHeightPx = heightPx;
    }

    pub fn computeRenderProps(): RenderProps {
        let props = RenderProps{
            slots: undefined,
            slotCount: _.maxLength,
            isFocused: _.isFocused,
            isHovering: !_.disabled && _.isHoveringInput,
        };
        let slotIdx: usize = 0;
        while (slotIdx < _.maxLength) : (slotIdx += 1) {
            let isActive = false;
            if (_.isFocused && _.mirrorSelectionStart != null && _.mirrorSelectionEnd != null) {
                const mss = _.mirrorSelectionStart.?;
                const mse = _.mirrorSelectionEnd.?;
                if ((mss == mse && slotIdx == mss) || (slotIdx >= mss && slotIdx < mse)) {
                    isActive = true;
                }
            }
            const ch: u8? = if (slotIdx < _.valueLen) _.valueBuf[slotIdx] else null;
            let ph: u8? = null;
            if (_.valueLen == 0 && slotIdx < _.placeholderLen) {
                ph = _.placeholderBuf[slotIdx];
            }
            props.slots[slotIdx] = SlotProps{
                isActive: isActive,
                char: ch,
                placeholderChar: ph,
                hasFakeCaret: isActive && ch == null,
            };
        }
        return props;
    }

    pub fn computeRootStyle(): RootStyleSnapshot {
        return RootStyleSnapshot{
            position: "relative",
            cursor: if (_.disabled) "default" else "text",
            userSelect: "none",
            webkitUserSelect: "none",
            pointerEvents: "none",
        };
    }

    pub fn computeInputStyle(): InputStyleSnapshot {
        const push = _.pwmb.willPushPWMBadge();
        return InputStyleSnapshot{
            position: "absolute",
            inset: "0",
            width: if (push) "calc(100% + " ++ PWM_BADGE_SPACE_WIDTH ++ ")" else "100%",
            clipPath: if (push) "inset(0 " ++ PWM_BADGE_SPACE_WIDTH ++ " 0 0)" else null,
            height: "100%",
            display: "flex",
            textAlign: _.textAlign.toCss(),
            opacity: "1",
            color: "transparent",
            pointerEvents: "all",
            background: "transparent",
            caretColor: "transparent",
            lineHeight: "1",
            letterSpacing: "-.5em",
            fontSize: "var(--root-height, 16px)",
            fontFamily: "monospace",
            fontVariantNumeric: "tabular-nums",
        };
    }

    pub fn buildStyleSheetRules(): StyleSheetRules {
        const r: [5][]const u8 = [
            "[data-input-otp]::selection { background: transparent !important; color: transparent !important; }",
            "[data-input-otp]:autofill { " ++ AUTOFILL_STYLES ++ " }",
            "[data-input-otp]:-webkit-autofill { " ++ AUTOFILL_STYLES ++ " }",
            "@supports (-webkit-touch-callout: none) { [data-input-otp] { letter-spacing: -.6em !important; font-weight: 100 !important; font-stretch: ultra-condensed; font-optical-sizing: none !important; left: -1px !important; right: 1px !important; } }",
            "[data-input-otp] + * { pointer-events: all !important; }",
        ];
        return StyleSheetRules{
            rules: r,
            count: 5,
            styleId: "input-otp-style",
            nonce: _.nonce,
        };
    }

    pub fn tickPWMBadge(*_, deltaMs: u32, chain: *const LayoutChain) {
        _.pwmb.tick(deltaMs, _.isFocused || _.isActiveElement, chain);
    }
};
