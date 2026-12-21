// Standard terminal capabilities and Value/Expansion types
// 1:1 port of terminfo/src/capability.rs

const std = @import("std");
import { TerminfoError } from "./error.cp";
import { Parameter, Context, expandInto, expandToOwned } from "./expand.cp";

/// Possible value types for terminal capabilities.
pub union(enum) Value {
    /// A boolean capability present in the database.
    True,
    /// A signed 32-bit integer capability.
    Number: i32,
    /// A byte-string capability (may contain `%` expansion sequences).
    String: []u8,

    /// Frees owned memory if `.String`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .String => |s| unsafe { allocator.free(s) },
            else => {},
        }
    }

    /// Deep-clones this `Value`.
    pub fn clone(allocator: std.mem.Allocator) -> !Value {
        return switch (_) {
            .True => Value { .True = {} },
            .Number => |n| Value { .Number = n },
            .String => |s| Value { .String = try unsafe { allocator.dupe(u8, s) } },
        };
    }

    /// Returns `true` if two `Value` instances are equal.
    pub fn eql(other: Value) -> bool {
        return switch (_) {
            .True => switch (other) { .True => true, else => false },
            .Number => |a| switch (other) { .Number => |b| a == b, else => false },
            .String => |a| switch (other) { .String => |b| std.mem.eql(u8, a, b), else => false },
        };
    }
}

/// Expansion builder helper for parametrized string capabilities.
pub struct Expansion {
    template: []const u8,
    params: [9]Parameter,
    param_count: usize,
    context: (*Context)?,

    /// Creates an `Expansion` for `template` with zero parameters.
    pub static fn init(template: []const u8) -> Expansion {
        let p: [9]Parameter = undefined;
        let i: usize = 0;
        while (i < 9) : (i += 1) {
            p[i] = Parameter.default();
        }
        return Expansion {
            template: template,
            params: p,
            param_count: 0,
            context: null,
        };
    }

    /// Attaches an explicit `Context` to preserve static/dynamic variables.
    pub fn with(ctx: *Context) -> Expansion {
        return Expansion {
            template: _.template,
            params: _.params,
            param_count: _.param_count,
            context: ctx,
        };
    }

    /// Appends a parameter (up to 9).
    pub fn arg(*_, param: Parameter) -> *Expansion {
        if (_.param_count < 9) {
            _.params[_.param_count] = param;
            _.param_count += 1;
        }
        return _;
    }

    /// Expands into `output`.
    pub fn to(allocator: std.mem.Allocator, output: *std.ArrayList(u8)) -> TerminfoError!void {
        let default_ctx = Context.init();
        const ctx_ptr = _.context orelse &default_ctx;
        try expandInto(allocator, _.template, output, _.params[0.._.param_count], ctx_ptr);
    }

    /// Expands into a freshly allocated owned byte slice.
    pub fn toVec(allocator: std.mem.Allocator) -> TerminfoError![]u8 {
        return expandToOwned(allocator, _.template, _.params[0.._.param_count], _.context);
    }
}

/// Generic typed boolean capability wrapper.
pub fn BoolCapability(comptime cap_name: []const u8) -> type {
    return struct {
        pub value: bool,
        const Self = @This();
        pub static fn name() -> []const u8 { return cap_name; }
        pub static fn fromValue(val: (*const Value)?) -> Self? {
            if (v := val) {
                return switch (v.*) {
                    .True => Self { value: true },
                    else => null,
                };
            }
            return Self { value: false };
        }
        pub fn intoValue(allocator: std.mem.Allocator) -> !Value? {
            * = allocator;
            if (_.value) {
                return Value { .True = {} };
            }
            return null;
        }
    };
}

/// Generic typed numeric capability wrapper.
pub fn NumberCapability(comptime cap_name: []const u8) -> type {
    return struct {
        pub value: i32,
        const Self = @This();
        pub static fn name() -> []const u8 { return cap_name; }
        pub static fn fromValue(val: (*const Value)?) -> Self? {
            if (v := val) {
                return switch (v.*) {
                    .Number => |n| Self { value: n },
                    else => null,
                };
            }
            return null;
        }
        pub fn intoValue(allocator: std.mem.Allocator) -> !Value? {
            * = allocator;
            return Value { .Number = _.value };
        }
    };
}

/// Generic typed string capability wrapper.
pub fn StringCapability(comptime cap_name: []const u8) -> type {
    return struct {
        pub value: []const u8,
        const Self = @This();
        pub static fn name() -> []const u8 { return cap_name; }
        pub static fn fromValue(val: (*const Value)?) -> Self? {
            if (v := val) {
                return switch (v.*) {
                    .String => |s| Self { value: s },
                    else => null,
                };
            }
            return null;
        }
        pub fn intoValue(allocator: std.mem.Allocator) -> !Value? {
            return Value { .String = try unsafe { allocator.dupe(u8, _.value) } };
        }
        pub fn asBytes() -> []const u8 {
            return _.value;
        }
        pub fn expand() -> Expansion {
            return Expansion.init(_.value);
        }
    };
}

// Standard typed capabilities (1:1 from terminfo/src/capability.rs)
pub const AutoLeftMargin = BoolCapability("auto_left_margin");
pub const AutoRightMargin = BoolCapability("auto_right_margin");
pub const BackColorErase = BoolCapability("back_color_erase");
pub const CanChange = BoolCapability("can_change");
pub const EatNewlineGlitch = BoolCapability("eat_newline_glitch");
pub const HasMetaKey = BoolCapability("has_meta_key");
pub const HasStatusLine = BoolCapability("has_status_line");
pub const Columns = NumberCapability("columns");
pub const InitTabs = NumberCapability("init_tabs");
pub const Lines = NumberCapability("lines");
pub const LinesOfMemory = NumberCapability("lines_of_memory");
pub const MagicCookieGlitch = NumberCapability("magic_cookie_glitch");
pub const PaddingBaudRate = NumberCapability("padding_baud_rate");
pub const VirtualTerminal = NumberCapability("virtual_terminal");
pub const WidthStatusLine = NumberCapability("width_status_line");
pub const NumLabels = NumberCapability("num_labels");
pub const LabelHeight = NumberCapability("label_height");
pub const LabelWidth = NumberCapability("label_width");
pub const MaxAttributes = NumberCapability("max_attributes");
pub const MaximumWindows = NumberCapability("maximum_windows");
pub const MaxColors = NumberCapability("max_colors");
pub const MaxPairs = NumberCapability("max_pairs");
pub const NoColorVideo = NumberCapability("no_color_video");
pub const BufferCapacity = NumberCapability("buffer_capacity");
pub const DotVertSpacing = NumberCapability("dot_vert_spacing");
pub const DotHorzSpacing = NumberCapability("dot_horz_spacing");
pub const MaxMicroAddress = NumberCapability("max_micro_address");
pub const MaxMicroJump = NumberCapability("max_micro_jump");
pub const MicroColSize = NumberCapability("micro_col_size");
pub const MicroLineSize = NumberCapability("micro_line_size");
pub const NumberOfPins = NumberCapability("number_of_pins");
pub const OutputResChar = NumberCapability("output_res_char");
pub const OutputResLine = NumberCapability("output_res_line");
pub const OutputResHorzInch = NumberCapability("output_res_horz_inch");
pub const OutputResVertInch = NumberCapability("output_res_vert_inch");
pub const PrintRate = NumberCapability("print_rate");
pub const WideCharSize = NumberCapability("wide_char_size");
pub const Buttons = NumberCapability("buttons");
pub const BitImageEntwining = NumberCapability("bit_image_entwining");
pub const BitImageType = NumberCapability("bit_image_type");
pub const MagicCookieGlitchUl = NumberCapability("magic_cookie_glitch_ul");
pub const CarriageReturnDelay = NumberCapability("carriage_return_delay");
pub const NewLineDelay = NumberCapability("new_line_delay");
pub const BackspaceDelay = NumberCapability("backspace_delay");
pub const HorizontalTabDelay = NumberCapability("horizontal_tab_delay");
pub const NumberOfFunctionKeys = NumberCapability("number_of_function_keys");
pub const BackTab = StringCapability("back_tab");
pub const Bell = StringCapability("bell");
pub const CarriageReturn = StringCapability("carriage_return");
pub const ClearAllTabs = StringCapability("clear_all_tabs");
pub const ClearScreen = StringCapability("clear_screen");
pub const ClrEol = StringCapability("clr_eol");
pub const ClrEos = StringCapability("clr_eos");
pub const CommandCharacter = StringCapability("command_character");
pub const CursorDown = StringCapability("cursor_down");
pub const CursorHome = StringCapability("cursor_home");
pub const CursorInvisible = StringCapability("cursor_invisible");
pub const CursorLeft = StringCapability("cursor_left");
pub const CursorMemAddress = StringCapability("cursor_mem_address");
pub const CursorNormal = StringCapability("cursor_normal");
pub const CursorRight = StringCapability("cursor_right");
pub const CursorToLl = StringCapability("cursor_to_ll");
pub const CursorUp = StringCapability("cursor_up");
pub const CursorVisible = StringCapability("cursor_visible");
pub const DeleteCharacter = StringCapability("delete_character");
pub const DeleteLine = StringCapability("delete_line");
pub const DisStatusLine = StringCapability("dis_status_line");
pub const DownHalfLine = StringCapability("down_half_line");
pub const EnterAltCharsetMode = StringCapability("enter_alt_charset_mode");
pub const EnterBlinkMode = StringCapability("enter_blink_mode");
pub const EnterBoldMode = StringCapability("enter_bold_mode");
pub const EnterCaMode = StringCapability("enter_ca_mode");
pub const EnterDeleteMode = StringCapability("enter_delete_mode");
pub const EnterDimMode = StringCapability("enter_dim_mode");
pub const EnterInsertMode = StringCapability("enter_insert_mode");
pub const EnterSecureMode = StringCapability("enter_secure_mode");
pub const EnterProtectedMode = StringCapability("enter_protected_mode");
pub const EnterReverseMode = StringCapability("enter_reverse_mode");
pub const EnterStandoutMode = StringCapability("enter_standout_mode");
pub const EnterUnderlineMode = StringCapability("enter_underline_mode");
pub const ExitAltCharsetMode = StringCapability("exit_alt_charset_mode");
pub const ExitAttributeMode = StringCapability("exit_attribute_mode");
pub const ExitCaMode = StringCapability("exit_ca_mode");
pub const ExitDeleteMode = StringCapability("exit_delete_mode");
pub const ExitInsertMode = StringCapability("exit_insert_mode");
pub const ExitStandoutMode = StringCapability("exit_standout_mode");
pub const ExitUnderlineMode = StringCapability("exit_underline_mode");
pub const FlashScreen = StringCapability("flash_screen");
pub const FormFeed = StringCapability("form_feed");
pub const FromStatusLine = StringCapability("from_status_line");
pub const Init1String = StringCapability("init_1string");
pub const Init2String = StringCapability("init_2string");
pub const Init3String = StringCapability("init_3string");
pub const InitFile = StringCapability("init_file");
pub const InsertCharacter = StringCapability("insert_character");
pub const InsertLine = StringCapability("insert_line");
pub const InsertPadding = StringCapability("insert_padding");
pub const KeyBackspace = StringCapability("key_backspace");
pub const KeyCATab = StringCapability("key_catab");
pub const KeyClear = StringCapability("key_clear");
pub const KeyCTab = StringCapability("key_ctab");
pub const KeyDc = StringCapability("key_dc");
pub const KeyDl = StringCapability("key_dl");
pub const KeyDown = StringCapability("key_down");
pub const KeyEic = StringCapability("key_eic");
pub const KeyEol = StringCapability("key_eol");
pub const KeyEos = StringCapability("key_eos");
pub const KeyF0 = StringCapability("key_f0");
pub const KeyF1 = StringCapability("key_f1");
pub const KeyF10 = StringCapability("key_f10");
pub const KeyF2 = StringCapability("key_f2");
pub const KeyF3 = StringCapability("key_f3");
pub const KeyF4 = StringCapability("key_f4");
pub const KeyF5 = StringCapability("key_f5");
pub const KeyF6 = StringCapability("key_f6");
pub const KeyF7 = StringCapability("key_f7");
pub const KeyF8 = StringCapability("key_f8");
pub const KeyF9 = StringCapability("key_f9");
pub const KeyHome = StringCapability("key_home");
pub const KeyIc = StringCapability("key_ic");
pub const KeyIl = StringCapability("key_il");
pub const KeyLeft = StringCapability("key_left");
pub const KeyLl = StringCapability("key_ll");
pub const KeyNPage = StringCapability("key_npage");
pub const KeyPPage = StringCapability("key_ppage");
pub const KeyRight = StringCapability("key_right");
pub const KeySf = StringCapability("key_sf");
pub const KeySr = StringCapability("key_sr");
pub const KeySTab = StringCapability("key_stab");
pub const KeyUp = StringCapability("key_up");
pub const KeypadLocal = StringCapability("keypad_local");
pub const KeypadXmit = StringCapability("keypad_xmit");
pub const LabF0 = StringCapability("lab_f0");
pub const LabF1 = StringCapability("lab_f1");
pub const LabF10 = StringCapability("lab_f10");
pub const LabF2 = StringCapability("lab_f2");
pub const LabF3 = StringCapability("lab_f3");
pub const LabF4 = StringCapability("lab_f4");
pub const LabF5 = StringCapability("lab_f5");
pub const LabF6 = StringCapability("lab_f6");
pub const LabF7 = StringCapability("lab_f7");
pub const LabF8 = StringCapability("lab_f8");
pub const LabF9 = StringCapability("lab_f9");
pub const MetaOff = StringCapability("meta_off");
pub const MetaOn = StringCapability("meta_on");
pub const Newline = StringCapability("newline");
pub const PadChar = StringCapability("pad_char");
pub const PKeyKey = StringCapability("pkey_key");
pub const PKeyLocal = StringCapability("pkey_local");
pub const PKeyXmit = StringCapability("pkey_xmit");
pub const PrintScreen = StringCapability("print_screen");
pub const PrtrOff = StringCapability("prtr_off");
pub const PrtrOn = StringCapability("prtr_on");
pub const RepeatChar = StringCapability("repeat_char");
pub const Reset1String = StringCapability("reset_1string");
pub const Reset2String = StringCapability("reset_2string");
pub const Reset3String = StringCapability("reset_3string");
pub const ResetFile = StringCapability("reset_file");
pub const RestoreCursor = StringCapability("restore_cursor");
pub const SaveCursor = StringCapability("save_cursor");
pub const ScrollForward = StringCapability("scroll_forward");
pub const ScrollReverse = StringCapability("scroll_reverse");
pub const SetTab = StringCapability("set_tab");
pub const SetWindow = StringCapability("set_window");
pub const Tab = StringCapability("tab");
pub const ToStatusLine = StringCapability("to_status_line");
pub const UnderlineChar = StringCapability("underline_char");
pub const UpHalfLine = StringCapability("up_half_line");
pub const InitProg = StringCapability("init_prog");
pub const KeyA1 = StringCapability("key_a1");
pub const KeyA3 = StringCapability("key_a3");
pub const KeyB2 = StringCapability("key_b2");
pub const KeyC1 = StringCapability("key_c1");
pub const KeyC3 = StringCapability("key_c3");
pub const PrtrNon = StringCapability("prtr_non");
pub const CharPadding = StringCapability("char_padding");
pub const AcsChars = StringCapability("acs_chars");
pub const PlabNorm = StringCapability("plab_norm");
pub const KeyBTab = StringCapability("key_btab");
pub const EnterXonMode = StringCapability("enter_xon_mode");
pub const ExitXonMode = StringCapability("exit_xon_mode");
pub const EnterAmMode = StringCapability("enter_am_mode");
pub const ExitAmMode = StringCapability("exit_am_mode");
pub const XonCharacter = StringCapability("xon_character");
pub const XoffCharacter = StringCapability("xoff_character");
pub const EnaAcs = StringCapability("ena_acs");
pub const LabelOn = StringCapability("label_on");
pub const LabelOff = StringCapability("label_off");
pub const KeyBeg = StringCapability("key_beg");
pub const KeyCancel = StringCapability("key_cancel");
pub const KeyClose = StringCapability("key_close");
pub const KeyCommand = StringCapability("key_command");
pub const KeyCopy = StringCapability("key_copy");
pub const KeyCreate = StringCapability("key_create");
pub const KeyEnd = StringCapability("key_end");
pub const KeyEnter = StringCapability("key_enter");
pub const KeyExit = StringCapability("key_exit");
pub const KeyFind = StringCapability("key_find");
pub const KeyHelp = StringCapability("key_help");
pub const KeyMark = StringCapability("key_mark");
pub const KeyMessage = StringCapability("key_message");
pub const KeyMove = StringCapability("key_move");
pub const KeyNext = StringCapability("key_next");
pub const KeyOpen = StringCapability("key_open");
pub const KeyOptions = StringCapability("key_options");
pub const KeyPrevious = StringCapability("key_previous");
pub const KeyPrint = StringCapability("key_print");
pub const KeyRedo = StringCapability("key_redo");
pub const KeyReference = StringCapability("key_reference");
pub const KeyRefresh = StringCapability("key_refresh");
pub const KeyReplace = StringCapability("key_replace");
pub const KeyRestart = StringCapability("key_restart");
pub const KeyResume = StringCapability("key_resume");
pub const KeySave = StringCapability("key_save");
pub const KeySuspend = StringCapability("key_suspend");
pub const KeyUndo = StringCapability("key_undo");
pub const KeySBeg = StringCapability("key_sbeg");
pub const KeySCancel = StringCapability("key_scancel");
pub const KeySCommand = StringCapability("key_scommand");
pub const KeySCopy = StringCapability("key_scopy");
pub const KeySCreate = StringCapability("key_screate");
pub const KeySDc = StringCapability("key_sdc");
pub const KeySDl = StringCapability("key_sdl");
pub const KeySelect = StringCapability("key_select");
pub const KeySEnd = StringCapability("key_send");
pub const KeySEol = StringCapability("key_seol");
pub const KeySExit = StringCapability("key_sexit");
pub const KeySFind = StringCapability("key_sfind");
pub const KeySHelp = StringCapability("key_shelp");
pub const KeySHome = StringCapability("key_shome");
pub const KeySIc = StringCapability("key_sic");
pub const KeySLeft = StringCapability("key_sleft");
pub const KeySMessage = StringCapability("key_smessage");
pub const KeySMove = StringCapability("key_smove");
pub const KeySNext = StringCapability("key_snext");
pub const KeySOptions = StringCapability("key_soptions");
pub const KeySPrevious = StringCapability("key_sprevious");
pub const KeySPrint = StringCapability("key_sprint");
pub const KeySRedo = StringCapability("key_sredo");
pub const KeySReplace = StringCapability("key_sreplace");
pub const KeySRight = StringCapability("key_sright");
pub const KeySRsume = StringCapability("key_srsume");
pub const KeySSave = StringCapability("key_ssave");
pub const KeySSuspend = StringCapability("key_ssuspend");
pub const KeySUndo = StringCapability("key_sundo");
pub const ReqForInput = StringCapability("req_for_input");
pub const KeyF11 = StringCapability("key_f11");
pub const KeyF12 = StringCapability("key_f12");
pub const KeyF13 = StringCapability("key_f13");
pub const KeyF14 = StringCapability("key_f14");
pub const KeyF15 = StringCapability("key_f15");
pub const KeyF16 = StringCapability("key_f16");
pub const KeyF17 = StringCapability("key_f17");
pub const KeyF18 = StringCapability("key_f18");
pub const KeyF19 = StringCapability("key_f19");
pub const KeyF20 = StringCapability("key_f20");
pub const KeyF21 = StringCapability("key_f21");
pub const KeyF22 = StringCapability("key_f22");
pub const KeyF23 = StringCapability("key_f23");
pub const KeyF24 = StringCapability("key_f24");
pub const KeyF25 = StringCapability("key_f25");
pub const KeyF26 = StringCapability("key_f26");
pub const KeyF27 = StringCapability("key_f27");
pub const KeyF28 = StringCapability("key_f28");
pub const KeyF29 = StringCapability("key_f29");
pub const KeyF30 = StringCapability("key_f30");
pub const KeyF31 = StringCapability("key_f31");
pub const KeyF32 = StringCapability("key_f32");
pub const KeyF33 = StringCapability("key_f33");
pub const KeyF34 = StringCapability("key_f34");
pub const KeyF35 = StringCapability("key_f35");
pub const KeyF36 = StringCapability("key_f36");
pub const KeyF37 = StringCapability("key_f37");
pub const KeyF38 = StringCapability("key_f38");
pub const KeyF39 = StringCapability("key_f39");
pub const KeyF40 = StringCapability("key_f40");
pub const KeyF41 = StringCapability("key_f41");
pub const KeyF42 = StringCapability("key_f42");
pub const KeyF43 = StringCapability("key_f43");
pub const KeyF44 = StringCapability("key_f44");
pub const KeyF45 = StringCapability("key_f45");
pub const KeyF46 = StringCapability("key_f46");
pub const KeyF47 = StringCapability("key_f47");
pub const KeyF48 = StringCapability("key_f48");
pub const KeyF49 = StringCapability("key_f49");
pub const KeyF50 = StringCapability("key_f50");
pub const KeyF51 = StringCapability("key_f51");
pub const KeyF52 = StringCapability("key_f52");
pub const KeyF53 = StringCapability("key_f53");
pub const KeyF54 = StringCapability("key_f54");
pub const KeyF55 = StringCapability("key_f55");
pub const KeyF56 = StringCapability("key_f56");
pub const KeyF57 = StringCapability("key_f57");
pub const KeyF58 = StringCapability("key_f58");
pub const KeyF59 = StringCapability("key_f59");
pub const KeyF60 = StringCapability("key_f60");
pub const KeyF61 = StringCapability("key_f61");
pub const KeyF62 = StringCapability("key_f62");
pub const KeyF63 = StringCapability("key_f63");
pub const ClrBol = StringCapability("clr_bol");
pub const ClearMargins = StringCapability("clear_margins");
pub const SetLeftMargin = StringCapability("set_left_margin");
pub const SetRightMargin = StringCapability("set_right_margin");
pub const LabelFormat = StringCapability("label_format");
pub const SetClock = StringCapability("set_clock");
pub const DisplayClock = StringCapability("display_clock");
pub const RemoveClock = StringCapability("remove_clock");
pub const CreateWindow = StringCapability("create_window");
pub const GotoWindow = StringCapability("goto_window");
pub const Hangup = StringCapability("hangup");
pub const DialPhone = StringCapability("dial_phone");
pub const QuickDial = StringCapability("quick_dial");
pub const Tone = StringCapability("tone");
pub const Pulse = StringCapability("pulse");
pub const FlashHook = StringCapability("flash_hook");
pub const FixedPause = StringCapability("fixed_pause");
pub const WaitTone = StringCapability("wait_tone");
pub const User0 = StringCapability("user0");
pub const User1 = StringCapability("user1");
pub const User2 = StringCapability("user2");
pub const User3 = StringCapability("user3");
pub const User4 = StringCapability("user4");
pub const User5 = StringCapability("user5");
pub const User6 = StringCapability("user6");
pub const User7 = StringCapability("user7");
pub const User8 = StringCapability("user8");
pub const User9 = StringCapability("user9");
pub const OrigPair = StringCapability("orig_pair");
pub const OrigColors = StringCapability("orig_colors");
pub const InitializeColor = StringCapability("initialize_color");
pub const InitializePair = StringCapability("initialize_pair");
pub const SetColorPair = StringCapability("set_color_pair");
pub const ChangeCharPitch = StringCapability("change_char_pitch");
pub const ChangeLinePitch = StringCapability("change_line_pitch");
pub const ChangeResHorz = StringCapability("change_res_horz");
pub const ChangeResVert = StringCapability("change_res_vert");
pub const DefineChar = StringCapability("define_char");
pub const EnterDoublewideMode = StringCapability("enter_doublewide_mode");
pub const EnterDraftQuality = StringCapability("enter_draft_quality");
pub const EnterItalicsMode = StringCapability("enter_italics_mode");
pub const EnterLeftwardMode = StringCapability("enter_leftward_mode");
pub const EnterMicroMode = StringCapability("enter_micro_mode");
pub const EnterNearLetterQuality = StringCapability("enter_near_letter_quality");
pub const EnterNormalQuality = StringCapability("enter_normal_quality");
pub const EnterShadowMode = StringCapability("enter_shadow_mode");
pub const EnterSubscriptMode = StringCapability("enter_subscript_mode");
pub const EnterSuperscriptMode = StringCapability("enter_superscript_mode");
pub const EnterUpwardMode = StringCapability("enter_upward_mode");
pub const ExitDoublewideMode = StringCapability("exit_doublewide_mode");
pub const ExitItalicsMode = StringCapability("exit_italics_mode");
pub const ExitLeftwardMode = StringCapability("exit_leftward_mode");
pub const ExitMicroMode = StringCapability("exit_micro_mode");
pub const ExitShadowMode = StringCapability("exit_shadow_mode");
pub const ExitSubscriptMode = StringCapability("exit_subscript_mode");
pub const ExitSuperscriptMode = StringCapability("exit_superscript_mode");
pub const ExitUpwardMode = StringCapability("exit_upward_mode");
pub const MicroColumnAddress = StringCapability("micro_column_address");
pub const MicroDown = StringCapability("micro_down");
pub const MicroLeft = StringCapability("micro_left");
pub const MicroRight = StringCapability("micro_right");
pub const MicroRowAddress = StringCapability("micro_row_address");
pub const MicroUp = StringCapability("micro_up");
pub const OrderOfPins = StringCapability("order_of_pins");
pub const SelectCharSet = StringCapability("select_char_set");
pub const SetBottomMargin = StringCapability("set_bottom_margin");
pub const SetBottomMarginParm = StringCapability("set_bottom_margin_parm");
pub const SetLeftMarginParm = StringCapability("set_left_margin_parm");
pub const SetRightMarginParm = StringCapability("set_right_margin_parm");
pub const SetTopMargin = StringCapability("set_top_margin");
pub const SetTopMarginParm = StringCapability("set_top_margin_parm");
pub const StartBitImage = StringCapability("start_bit_image");
pub const StartCharSetDef = StringCapability("start_char_set_def");
pub const StopBitImage = StringCapability("stop_bit_image");
pub const StopCharSetDef = StringCapability("stop_char_set_def");
pub const SubscriptCharacters = StringCapability("subscript_characters");
pub const SuperscriptCharacters = StringCapability("superscript_characters");
pub const TheseCauseCr = StringCapability("these_cause_cr");
pub const ZeroMotion = StringCapability("zero_motion");
pub const CharSetNames = StringCapability("char_set_names");
pub const KeyMouse = StringCapability("key_mouse");
pub const MouseInfo = StringCapability("mouse_info");
pub const ReqMousePos = StringCapability("req_mouse_pos");
pub const GetMouse = StringCapability("get_mouse");
pub const PkeyPlab = StringCapability("pkey_plab");
pub const DeviceType = StringCapability("device_type");
pub const CodeSetInit = StringCapability("code_set_init");
pub const Set0DesSeq = StringCapability("set0_des_seq");
pub const Set1DesSeq = StringCapability("set1_des_seq");
pub const Set2DesSeq = StringCapability("set2_des_seq");
pub const Set3DesSeq = StringCapability("set3_des_seq");
pub const SetLrMargin = StringCapability("set_lr_margin");
pub const SetTbMargin = StringCapability("set_tb_margin");
pub const BitImageRepeat = StringCapability("bit_image_repeat");
pub const BitImageNewline = StringCapability("bit_image_newline");
pub const BitImageCarriageReturn = StringCapability("bit_image_carriage_return");
pub const ColorNames = StringCapability("color_names");
pub const DefineBitImageRegion = StringCapability("define_bit_image_region");
pub const EndBitImageRegion = StringCapability("end_bit_image_region");
pub const SetColorBand = StringCapability("set_color_band");
pub const SetPageLength = StringCapability("set_page_length");
pub const DisplayPcChar = StringCapability("display_pc_char");
pub const EnterPcCharsetMode = StringCapability("enter_pc_charset_mode");
pub const ExitPcCharsetMode = StringCapability("exit_pc_charset_mode");
pub const EnterScancodeMode = StringCapability("enter_scancode_mode");
pub const ExitScancodeMode = StringCapability("exit_scancode_mode");
pub const PcTermOptions = StringCapability("pc_term_options");
pub const ScancodeEscape = StringCapability("scancode_escape");
pub const AltScancodeEsc = StringCapability("alt_scancode_esc");
pub const EnterHorizontalHlMode = StringCapability("enter_horizontal_hl_mode");
pub const EnterLeftHlMode = StringCapability("enter_left_hl_mode");
pub const EnterLowHlMode = StringCapability("enter_low_hl_mode");
pub const EnterRightHlMode = StringCapability("enter_right_hl_mode");
pub const EnterTopHlMode = StringCapability("enter_top_hl_mode");
pub const EnterVerticalHlMode = StringCapability("enter_vertical_hl_mode");
pub const SetAAttributes = StringCapability("set_a_attributes");
pub const SetPglenInch = StringCapability("set_pglen_inch");
pub const TermcapInit2 = StringCapability("termcap_init2");
pub const TermcapReset = StringCapability("termcap_reset");
pub const LinefeedIfNotLf = StringCapability("linefeed_if_not_lf");
pub const BackspaceIfNotBs = StringCapability("backspace_if_not_bs");
pub const OtherNonFunctionKeys = StringCapability("other_non_function_keys");
pub const ArrowKeyMap = StringCapability("arrow_key_map");
pub const AcsULcorner = StringCapability("acs_ulcorner");
pub const AcsLLcorner = StringCapability("acs_llcorner");
pub const AcsURcorner = StringCapability("acs_urcorner");
pub const AcsLRcorner = StringCapability("acs_lrcorner");
pub const AcsLTee = StringCapability("acs_ltee");
pub const AcsRTee = StringCapability("acs_rtee");
pub const AcsBTee = StringCapability("acs_btee");
pub const AcsTTee = StringCapability("acs_ttee");
pub const AcsHLine = StringCapability("acs_hline");
pub const AcsVLine = StringCapability("acs_vline");
pub const AcsPlus = StringCapability("acs_plus");
pub const MemoryLock = StringCapability("memory_lock");
pub const MemoryUnlock = StringCapability("memory_unlock");
pub const BoxChars1 = StringCapability("box_chars_1");
pub const ChangeScrollRegion = StringCapability("change_scroll_region");
pub const ColumnAddress = StringCapability("column_address");
pub const CursorAddress = StringCapability("cursor_address");
pub const EraseChars = StringCapability("erase_chars");
pub const ParmDch = StringCapability("parm_dch");
pub const ParmDeleteLine = StringCapability("parm_delete_line");
pub const ParmDownCursor = StringCapability("parm_down_cursor");
pub const ParmIch = StringCapability("parm_ich");
pub const ParmIndex = StringCapability("parm_index");
pub const ParmInsertLine = StringCapability("parm_insert_line");
pub const ParmLeftCursor = StringCapability("parm_left_cursor");
pub const ParmRightCursor = StringCapability("parm_right_cursor");
pub const ParmRindex = StringCapability("parm_rindex");
pub const ParmUpCursor = StringCapability("parm_up_cursor");
pub const ParmDownMicro = StringCapability("parm_down_micro");
pub const ParmLeftMicro = StringCapability("parm_left_micro");
pub const ParmRightMicro = StringCapability("parm_right_micro");
pub const ParmUpMicro = StringCapability("parm_up_micro");
pub const RowAddress = StringCapability("row_address");
pub const SetAttributes = StringCapability("set_attributes");
pub const SetAForeground = StringCapability("set_a_foreground");
pub const SetABackground = StringCapability("set_a_background");
pub const SetForeground = StringCapability("set_foreground");
pub const SetBackground = StringCapability("set_background");
pub const SetClipboard = StringCapability("Ms");
pub const SetCursorStyle = StringCapability("Ss");
pub const ResetCursorStyle = StringCapability("Se");
pub const SetTrueColorForeground = StringCapability("8f");
pub const SetTrueColorBackground = StringCapability("8b");
pub const ResetCursorColor = StringCapability("Cr");
pub const SetCursorColor = StringCapability("Cs");
