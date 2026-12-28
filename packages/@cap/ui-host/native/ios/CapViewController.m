// Origin: Ported from _ref/blood/pkg/ui/ios/BloodViewController.m (MIT, anomalyco/blood, commit 302a713fa5f2)
// Native iOS UIKit + Metal host adapter: `UIView` + `CAMetalLayer` + `CADisplayLink` +
// `UITextFieldDelegate` CJK IME mirroring + `UIAccessibilityElement` VoiceOver, reusing `UiMetal`.
#import "CapViewController.h"
#import "CapIosApp.h"
#import "ui_abi.h"
#import <QuartzCore/CAMetalLayer.h>
#import <math.h>
#import <string.h>

@interface CapSurface : UIView <UITextFieldDelegate>
@property(nonatomic) uint64_t handle;
@property(nonatomic) uint64_t field, mirrored;
@property(nonatomic, copy) NSString *fieldText;
@property(nonatomic) NSRange fieldSelection;
@property(nonatomic) UiMetal *renderer;
@property(nonatomic) NSURL *snapshotURL;
@property(nonatomic) CADisplayLink *link;
@property(nonatomic) UITextField *input;
@property(nonatomic) NSUInteger editorBytes;
@property(nonatomic) NSDictionary<NSNumber *, UIAccessibilityElement *> *elements;
@property(nonatomic, weak) UITouch *finger;
@property(nonatomic) CGPoint origin, previous;
@property(nonatomic) BOOL dragging, controlDrag, wantsKeyboard, mirroring, suspended, retry, inFlight;
@property(nonatomic) CGSize size;
@property(nonatomic) CGFloat scale;
- (BOOL)send:(uint32_t)kind mods:(uint32_t)mods a:(int32_t)a b:(int32_t)b text:(NSData *)text;
@end

@interface CapElement : UIAccessibilityElement
@property(nonatomic) uint64_t node;
@end

static UIAccessibilityTraits capA11yTraitsForNode(const CapA11yNode *node) {
    UIAccessibilityTraits traits = UIAccessibilityTraitStaticText;
    if (node->role == CAP_IOS_A11Y_ROLE_BUTTON || node->role == CAP_IOS_A11Y_ROLE_SWITCH) {
        traits = UIAccessibilityTraitButton;
        if (node->role == CAP_IOS_A11Y_ROLE_SWITCH) {
            if (@available(iOS 17.0, *)) {
                traits |= UIAccessibilityTraitToggleButton;
            }
        }
    }
    if (node->flags & CAP_IOS_A11Y_FLAG_DISABLED) traits |= UIAccessibilityTraitNotEnabled;
    if (node->flags & (CAP_IOS_A11Y_FLAG_SELECTED | CAP_IOS_A11Y_FLAG_CHECKED)) {
        traits |= UIAccessibilityTraitSelected;
    }
    return traits;
}

@implementation CapElement
- (BOOL)accessibilityActivate {
    if (!(self.accessibilityTraits & UIAccessibilityTraitButton) ||
        (self.accessibilityTraits & UIAccessibilityTraitNotEnabled)) return NO;
    CapSurface *surface = self.accessibilityContainer;
    if (surface.elements[@(_node)] != self) return NO;
    return [surface send:CAP_IOS_EV_A11Y_ACTION
                    mods:CAP_IOS_A11Y_ACT_PRESS
                       a:(int32_t)_node
                       b:(int32_t)(_node >> 32)
                    text:nil];
}
@end

// Active synchronous borrows keyed by CP iOS surface handle (main thread only).
// Never interpret an opaque CP handle integer as a raw native pointer.
static NSMapTable<NSNumber *, CapSurface *> *capActiveSurfaces(void) {
    static NSMapTable<NSNumber *, CapSurface *> *table;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        table = [NSMapTable strongToWeakObjectsMapTable];
    });
    return table;
}

static CapSurface *capLookupSurface(uint64_t h) {
    if (!h || !NSThread.isMainThread) return nil;
    CapSurface *s = [capActiveSurfaces() objectForKey:@(h)];
    return s && s.inFlight && s.handle == h ? s : nil;
}

static NSString *capUtf8Span(const uint8_t *p, uint64_t n, uint32_t start, uint32_t size) {
    if (!size || start > n || size > n - start) return nil;
    return [[NSString alloc] initWithBytes:p + start length:size encoding:NSUTF8StringEncoding];
}

float cap_ios_ui_measure_text(
    uint64_t h, const uint8_t *p, uint64_t n, float pt, uint64_t weight,
    const uint8_t *family, uint64_t len
) {
    CapSurface *s = capLookupSurface(h);
    if (!s || !s.renderer) return 0.0f;
    return ui_metal_measure_text(s.renderer, p, n, pt, (uint32_t)weight, family, len);
}

uint64_t cap_ios_ui_font_metrics(uint64_t h, float size_pt, uint64_t face, float *out, uint64_t out_cap) {
    CapSurface *s = capLookupSurface(h);
    if (!s || !s.renderer || !out || out_cap < 4u || face > UINT32_MAX) return 0;
    float m[4] = { 0 };
    if (!ui_metal_font_metrics(s.renderer, size_pt, (uint32_t)face, m)) return 0;
    memcpy(out, m, sizeof m);
    return 4;
}

uint64_t cap_ios_ui_toggle_fullscreen(uint64_t h) { (void)h; return 0; }

uint64_t cap_ios_ui_present_frame(
    uint64_t h,
    const CapQuadInst *q, uint64_t nq,
    const CapTriInst *tri, uint64_t nt,
    const CapIconRun *icons, uint64_t ni,
    const CapTextRun *runs, uint64_t nr,
    const uint8_t *bytes, uint64_t nb,
    const CapStrokeInst *lines, uint64_t nl,
    const CapImageInst *images, uint64_t nm,
    const CapClipRect *clips, uint64_t nc,
    uint64_t flags, uint64_t sidebar
) {
    CapSurface *s = capLookupSurface(h);
    // Accept known PresentArgs.flags bits: active (0x1), frame kind (0x6), offscreen (0x8), sync tx (0x10).
    const uint64_t known_flags = 1uLL | 6uLL | (uint64_t)UI_PRESENT_OFFSCREEN | (uint64_t)UI_PRESENT_SYNC_TX;
    if (!s || (flags & ~known_flags) != 0uLL || sidebar || (nq | nt | ni | nr | nl | nc) > UINT32_MAX) return 0;
    bool offscreen = (flags & UI_PRESENT_OFFSCREEN) != 0uLL;
    bool sync_tx = ((flags & UI_PRESENT_SYNC_TX) != 0uLL) && [NSThread isMainThread];
    if (nm) NSLog(@"Cap iOS: image uploads unavailable");
    // Extend a solid root behind the safe area, using the same linear sRGB as Metal.
    if (!offscreen && nq && q[0].rect[2] >= s.size.width && q[0].rect[3] >= s.size.height) {
        const QuadInst *mq = (const QuadInst *)q;
        if (mq[0].fill[3] == 1) {
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB);
            CGFloat rgba[] = { mq[0].fill[0], mq[0].fill[1], mq[0].fill[2], 1 };
            CGColorRef color = CGColorCreate(space, rgba);
            s.superview.backgroundColor = [UIColor colorWithCGColor:color];
            CGColorRelease(color);
            CGColorSpaceRelease(space);
        }
    }
    uint64_t dropped = ui_metal_dropped_frames(s.renderer);
    uint64_t us = ui_metal_render_frame(
        s.renderer,
        (const QuadInst *)q, (uint32_t)nq,
        (const TriInst *)tri, (uint32_t)nt,
        (const IconRun *)icons, (uint32_t)ni,
        (const TextRun *)runs, (uint32_t)nr,
        bytes, nb,
        (const StrokeInst *)lines, (uint32_t)nl,
        (const ImageInst *)images, (uint32_t)nm,
        (const ClipRect *)clips, (uint32_t)nc,
        0,
        (sync_tx ? UI_METAL_FRAME_SYNC : 0u) | (offscreen ? UI_METAL_FRAME_OFFSCREEN : 0u)
    );
    if (sync_tx) ui_metal_trace_sync_tx(s.renderer, 8u, false, 0uLL);
    s.retry = ui_metal_dropped_frames(s.renderer) != dropped;
    return us;
}

uint64_t cap_ios_ui_a11y_update(
    uint64_t h,
    const CapA11yNode *nodes, uint64_t count,
    const uint64_t *removed, uint64_t removedCount,
    const uint8_t *p, uint64_t n,
    uint64_t focus, uint64_t focusChanged
) {
    (void)removed; (void)focus; (void)focusChanged;
    CapSurface *s = capLookupSurface(h);
    // `IosSurface.showSingleLine` submits the full clipped `visible()` snapshot.
    if (!s || count > UINT32_MAX || (count && !nodes) || (removedCount && !removed) || (n && !p)) return 0;
    // Focused single-line editor sync: a lone zero-area TextField pushed after visible(), never exposed to VoiceOver.
    BOOL editor = count == 1
        && nodes[0].role == CAP_IOS_A11Y_ROLE_TEXT_FIELD
        && nodes[0].w == 0.0f && nodes[0].h == 0.0f;
    if (editor) {
        s.field = nodes[0].id;
        s.fieldText = nodes[0].value_len ? (capUtf8Span(p, n, nodes[0].value_at, nodes[0].value_len) ?: @"") : @"";
        uint32_t lo = nodes[0].pos_in_set;
        uint32_t hi = nodes[0].set_size >= lo ? nodes[0].set_size : lo;
        s.fieldSelection = NSMakeRange(lo, hi - lo);
        return 1;
    }
    s.field = 0;
    s.fieldText = nil;
    s.fieldSelection = NSMakeRange(0, 0);
    NSArray *prevOrdered = s.accessibilityElements;
    BOOL layoutChanged = (prevOrdered == nil && count > 0) || (prevOrdered.count != count);
    NSMutableArray *ordered = [NSMutableArray arrayWithCapacity:(NSUInteger)count];
    NSMutableDictionary *next = [NSMutableDictionary dictionaryWithCapacity:(NSUInteger)count];
    for (uint64_t i = 0; i < count; i++) {
        const CapA11yNode *node = &nodes[i];
        NSNumber *key = @(node->id);
        CapElement *existing = (CapElement *)s.elements[key];
        CapElement *e = existing ?: [[CapElement alloc] initWithAccessibilityContainer:s];
        CGRect frame = CGRectMake(node->x, node->y, node->w, node->h);
        if (!layoutChanged && (!existing || prevOrdered[(NSUInteger)i] != e ||
            !CGRectEqualToRect(e.accessibilityFrameInContainerSpace, frame))) {
            layoutChanged = YES;
        }
        e.node = node->id;
        e.accessibilityLabel = capUtf8Span(p, n, node->label_at, node->label_len);
        e.accessibilityValue = capUtf8Span(p, n, node->value_at, node->value_len);
        e.accessibilityTraits = capA11yTraitsForNode(node);
        e.accessibilityFrameInContainerSpace = frame;
        next[key] = e;
        [ordered addObject:e];
    }
    s.elements = next;
    s.accessibilityElements = ordered;
    if (layoutChanged) {
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, nil);
    }
    return 1;
}

uint64_t cap_ios_ui_a11y_announce(uint64_t h, const uint8_t *p, uint64_t n, uint64_t polite) {
    CapSurface *s = capLookupSurface(h);
    if (!s || !p || !n || n > UINT32_MAX) return 0;
    NSString *msg = capUtf8Span(p, n, 0, (uint32_t)n);
    if (!msg.length) return 0;
    NSAttributedString *attr = [[NSAttributedString alloc]
        initWithString:msg
            attributes:@{ UIAccessibilitySpeechAttributeQueueAnnouncement: @(polite != 0) }];
    UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, attr);
    return 1;
}

uint64_t cap_ios_ui_set_ime_cursor(uint64_t h, const CapImeCursor *cursor, uint64_t count) {
    CapSurface *s = capLookupSurface(h);
    if (!s || count != 1 || !cursor) return 0;
    if (cursor->active) {
        uint32_t lo = cursor->sel_start;
        uint32_t hi = cursor->sel_end >= lo ? cursor->sel_end : lo;
        s.fieldSelection = NSMakeRange(lo, hi - lo);
    }
    return 1;
}

static int32_t capFixedPt(CGFloat x) { return (int32_t)lrint(x * 16.0); }

@implementation CapSurface
+ (Class)layerClass { return CAMetalLayer.class; }
- (BOOL)canBecomeFirstResponder { return YES; }

- (instancetype)initWithFrame:(CGRect)frame {
    if (!(self = [super initWithFrame:frame])) return nil;
    // Only the system input session lives here. `@cap/ui` paints the entire field via Metal.
    _input = [[UITextField alloc] initWithFrame:CGRectZero];
    _input.autocorrectionType = UITextAutocorrectionTypeNo;
    _input.isAccessibilityElement = NO;
    _input.autocapitalizationType = UITextAutocapitalizationTypeSentences;
    _input.returnKeyType = UIReturnKeyDone;
    _input.delegate = self;
    [self addSubview:_input];
    [self addGestureRecognizer:[[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(hover:)]];
    NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
    [nc addObserver:self selector:@selector(edited:) name:UITextFieldTextDidChangeNotification object:_input];
    [nc addObserver:self selector:@selector(suspend:) name:UIApplicationWillResignActiveNotification object:nil];
    [nc addObserver:self selector:@selector(resume:) name:UIApplicationDidBecomeActiveNotification object:nil];
    return self;
}

- (void)didMoveToWindow {
    [super didMoveToWindow];
    [_link invalidate];
    _link = nil;
    if (!self.window) { [self suspend:nil]; return; }
    _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
    _link.paused = YES;
    [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    [self resume:nil];
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    if (_handle) cap_ios_close(_handle);
    if (_renderer) ui_metal_destroy(_renderer);
}

- (void)suspend:(NSNotification *)notification {
    (void)notification;
    _finger = nil;
    _controlDrag = NO;
    _dragging = NO;
    _suspended = YES;
    _link.paused = YES;
}

- (void)resume:(NSNotification *)notification {
    (void)notification;
    _suspended = NO;
    _size = CGSizeZero;
    [self setNeedsLayout];
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize size = CGSizeMake(floor(self.bounds.size.width), floor(self.bounds.size.height));
    CGFloat scale = self.window.screen.scale;
    if (_suspended || !self.window || size.width < 1 || size.height < 1 || scale <= 0) return;
    if (_handle && _renderer && CGSizeEqualToSize(_size, size) && _scale == scale) return;
    _finger = nil;
    _controlDrag = NO;
    _dragging = NO;
    if (!_handle) {
        NSData *data = _snapshotURL ? [NSData dataWithContentsOfURL:_snapshotURL] : nil;
        _handle = cap_ios_open(data.bytes, data.length);
        if (!_handle) {
            NSLog(@"Cannot open Cap iOS snapshot: %s", cap_ios_last_error_msg());
            return;
        }
    }
    if (!_renderer) {
        _renderer = ui_metal_create((__bridge void *)self.layer, (uint32_t)size.width, (uint32_t)size.height, (float)scale, false);
        if (!_renderer) {
            NSLog(@"Cannot initialize Metal renderer");
            return;
        }
    } else {
        ui_metal_resize(_renderer, (uint32_t)size.width, (uint32_t)size.height, (float)scale);
    }
    _size = size;
    _scale = scale;
    [self send:CAP_IOS_EV_RESIZE mods:0 a:capFixedPt(size.width) b:capFixedPt(size.height) text:nil];
}

- (void)tick:(CADisplayLink *)link {
    (void)link;
    [self send:(_retry ? CAP_IOS_EV_RESIZE : CAP_IOS_EV_TICK)
          mods:0
             a:capFixedPt(_size.width)
             b:capFixedPt(_size.height)
          text:nil];
}

- (NSRange)selection {
    NSString *current = _input.text ?: @"";
    UITextRange *r = _input.selectedTextRange;
    if (!r) return NSMakeRange(current.length, 0);
    NSInteger start = [_input offsetFromPosition:_input.beginningOfDocument toPosition:r.start];
    NSInteger len = [_input offsetFromPosition:r.start toPosition:r.end];
    if (start < 0) start = 0;
    if (len < 0) len = 0;
    NSUInteger uStart = MIN((NSUInteger)start, current.length);
    NSUInteger uLen = MIN((NSUInteger)len, current.length - uStart);
    return NSMakeRange(uStart, uLen);
}

// Mirrors `@cap/ui`'s focused field text and UTF-16 selection into the hidden UITextField.
- (void)mirror:(BOOL)edited {
    if (!_fieldText) return;
    BOOL switched = _mirrored != _field;
    if (!switched && _input.markedTextRange) return;
    NSString *current = _input.text ?: @"";
    NSRange at = _fieldSelection;
    if (edited && !switched) {
        at = [self selection];
        if (![current isEqualToString:_fieldText]) {
            NSUInteger tail = current.length >= NSMaxRange(at) ? current.length - NSMaxRange(at) : 0;
            at = NSMakeRange(_fieldText.length > tail ? _fieldText.length - tail : 0, 0);
        }
    }
    BOOL replaced = switched || ![current isEqualToString:_fieldText];
    if (replaced) _input.text = _fieldText;
    _mirrored = _field;
    NSUInteger n = _fieldText.length;
    NSUInteger start = MIN(at.location, n);
    NSUInteger end = MIN(NSMaxRange(at), n);
    NSRange clamped = NSMakeRange(start, end >= start ? end - start : 0);
    if (!replaced && NSEqualRanges(clamped, [self selection])) return;
    UITextPosition *a = [_input positionFromPosition:_input.beginningOfDocument offset:(NSInteger)clamped.location];
    UITextPosition *b = [_input positionFromPosition:_input.beginningOfDocument offset:(NSInteger)NSMaxRange(clamped)];
    if (a && b) _input.selectedTextRange = [_input textRangeFromPosition:a toPosition:b];
}

// Defers opening/closing the software keyboard while a touch is active so
// keyboardLayoutGuide resizes never cancel an in-flight button press or drag.
- (void)syncKeyboard:(BOOL)edited {
    if (_wantsKeyboard) {
        _mirroring = YES;
        if (_input.isFirstResponder) {
            [self mirror:edited];
        } else if (!_finger) {
            [self mirror:NO];
            if ([_input becomeFirstResponder]) [self mirror:NO];
        }
        _mirroring = NO;
    } else if (!_finger && (_input.isFirstResponder || _input.hasText || _mirrored)) {
        _mirroring = YES;
        if (_input.isFirstResponder) [_input resignFirstResponder];
        _input.text = @"";
        _mirrored = 0;
        _mirroring = NO;
    }
}

- (BOOL)send:(uint32_t)kind mods:(uint32_t)mods a:(int32_t)a b:(int32_t)b text:(NSData *)text {
    if (_suspended || !_renderer || !_handle || _inFlight || !NSThread.isMainThread) return NO;
    uint64_t handle = _handle;
    NSNumber *key = @(handle);
    NSMapTable<NSNumber *, CapSurface *> *active = capActiveSurfaces();
    if ([active objectForKey:key]) return NO;
    _inFlight = YES;
    [active setObject:self forKey:key];
    uint32_t requests = cap_ios_event(
        handle, kind, mods, a, b,
        (uint64_t)(CACurrentMediaTime() * 1e9),
        UIAccessibilityIsReduceMotionEnabled() ? 1u : 0u,
        text.bytes, text.length
    );
    if ([active objectForKey:key] == self) [active removeObjectForKey:key];
    _inFlight = NO;
    if (cap_ios_last_error_code()) {
        NSLog(@"Cap iOS frame failed: %s", cap_ios_last_error_msg());
        _link.paused = YES;
        return NO;
    }
    _link.paused = !_retry && !(requests & CAP_IOS_REQ_WANTS_FRAME);
    if (kind == CAP_IOS_EV_DOWN && _finger) _controlDrag = (requests & CAP_IOS_REQ_DRAGGING) != 0;
    else if (!_finger) _controlDrag = NO;
    if ((requests & CAP_IOS_REQ_SNAPSHOT) && _snapshotURL) {
        NSMutableData *data = [NSMutableData dataWithLength:8192];
        uint64_t n = cap_ios_snapshot(_handle, data.mutableBytes, data.length);
        if (n > data.length) {
            data.length = (NSUInteger)n;
            n = cap_ios_snapshot(_handle, data.mutableBytes, data.length);
        }
        NSError *error = nil;
        if (n && n <= data.length) data.length = (NSUInteger)n;
        if (!n || n > data.length || ![data writeToURL:_snapshotURL options:NSDataWritingAtomic error:&error]) {
            NSLog(@"Cannot save Cap iOS snapshot: %@", error);
        }
    }
    _editorBytes = requests >> 8;
    _wantsKeyboard = (requests & CAP_IOS_REQ_WANTS_KEYBOARD) != 0;
    [self syncKeyboard:(kind == CAP_IOS_EV_COMMIT || kind == CAP_IOS_EV_PREEDIT)];
    return YES;
}

- (void)point:(uint32_t)kind at:(CGPoint)p {
    [self send:kind mods:0 a:capFixedPt(p.x) b:capFixedPt(p.y) text:nil];
}

- (void)hover:(UIHoverGestureRecognizer *)recognizer {
    if (!_finger) {
        CGPoint pt = (recognizer.state == UIGestureRecognizerStateEnded)
            ? CGPointMake(-1, -1)
            : [recognizer locationInView:self];
        [self point:CAP_IOS_EV_MOVE at:pt];
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    _finger = touches.anyObject;
    _origin = _previous = [_finger locationInView:self];
    _dragging = _controlDrag = NO;
    [self point:CAP_IOS_EV_DOWN at:_origin];
}

- (void)track:(UITouch *)touch {
    CGPoint p = [touch locationInView:self];
    if (_controlDrag) {
        if (!CGPointEqualToPoint(p, _previous)) {
            _previous = p;
            [self point:CAP_IOS_EV_MOVE at:p];
        }
        return;
    }
    if (!_dragging && hypot(p.x - _origin.x, p.y - _origin.y) > 7.0) {
        _dragging = YES;
        [self point:CAP_IOS_EV_BLUR at:_origin];
    }
    if (_dragging) {
        // EV_SCROLL uses content-motion sign (+b moves content down, matching AppKit scrollingDeltaY).
        [self send:CAP_IOS_EV_SCROLL mods:0 a:0 b:capFixedPt(p.y - _previous.y) text:nil];
        _previous = p;
    }
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if (_finger && [touches containsObject:_finger]) [self track:_finger];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if (!_finger || ![touches containsObject:_finger]) return;
    UITouch *touch = _finger;
    [self track:touch];
    BOOL wasDragging = _dragging;
    _finger = nil;
    _controlDrag = NO;
    _dragging = NO;
    if (!wasDragging) [self point:CAP_IOS_EV_UP at:[touch locationInView:self]];
    else [self syncKeyboard:NO];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if (!_finger || (touches && ![touches containsObject:_finger])) return;
    _finger = nil;
    _controlDrag = NO;
    _dragging = NO;
    [self point:CAP_IOS_EV_BLUR at:_origin];
}

- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction {
    if (direction != UIAccessibilityScrollDirectionDown && direction != UIAccessibilityScrollDirectionUp) return NO;
    [self point:CAP_IOS_EV_MOVE at:CGPointMake(_size.width / 2.0, _size.height / 2.0)];
    CGFloat delta = _size.height / 3.0 * (direction == UIAccessibilityScrollDirectionDown ? -1.0 : 1.0);
    [self send:CAP_IOS_EV_SCROLL mods:0 a:0 b:capFixedPt(delta) text:nil];
    UIAccessibilityPostNotification(UIAccessibilityPageScrolledNotification, nil);
    return YES;
}

- (void)textFieldDidChangeSelection:(UITextField *)field {
    if (_mirroring || _inFlight || !_wantsKeyboard || _mirrored != _field || !_fieldText || field.markedTextRange) return;
    NSString *current = field.text ?: @"";
    if (![current isEqualToString:_fieldText]) return;
    NSRange r = [self selection];
    if (!NSEqualRanges(r, _fieldSelection)) {
        _fieldSelection = r;
        [self send:CAP_IOS_EV_SELECT mods:0 a:(int32_t)r.location b:(int32_t)NSMaxRange(r) text:nil];
    }
}

- (void)edited:(NSNotification *)notification {
    (void)notification;
    if (_mirroring || !_wantsKeyboard) return;
    NSData *text = [(_input.text ?: @"") dataUsingEncoding:NSUTF8StringEncoding];
    [self send:(_input.markedTextRange ? CAP_IOS_EV_PREEDIT : CAP_IOS_EV_COMMIT) mods:0 a:0 b:0 text:text];
    [self textFieldDidChangeSelection:_input];
}

- (BOOL)textField:(UITextField *)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)replacement {
    NSString *current = field.text ?: @"";
    if (NSMaxRange(range) > current.length) return NO;
    NSString *value = [current stringByReplacingCharactersInRange:range withString:replacement];
    NSUInteger oldBytes = [current lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    NSUInteger newBytes = [value lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    return (newBytes <= _editorBytes || newBytes < oldBytes) &&
           [value rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet].location == NSNotFound;
}

- (BOOL)textFieldShouldReturn:(UITextField *)field {
    if (!field.markedTextRange) [self send:CAP_IOS_EV_KEY mods:0 a:UI_KEY_ENTER b:0 text:nil];
    return NO;
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    UIKey *key = presses.anyObject.key;
    if (key && (key.keyCode == UIKeyboardHIDUsageKeyboardEscape ||
                key.keyCode == UIKeyboardHIDUsageKeyboardTab ||
                key.keyCode == UIKeyboardHIDUsageKeyboardReturnOrEnter)) {
        int code = (key.keyCode == UIKeyboardHIDUsageKeyboardEscape) ? UI_KEY_ESCAPE :
                   (key.keyCode == UIKeyboardHIDUsageKeyboardTab) ? UI_KEY_TAB : UI_KEY_ENTER;
        uint32_t mods = (key.modifierFlags & UIKeyModifierShift) ? UI_MOD_SHIFT : 0u;
        [self send:CAP_IOS_EV_KEY mods:mods a:code b:0 text:nil];
    } else {
        [super pressesBegan:presses withEvent:event];
    }
}
@end

@implementation CapViewController {
    NSURL *_url;
}

- (instancetype)initWithSnapshotURL:(NSURL *)url {
    if ((self = [super initWithNibName:nil bundle:nil])) _url = url;
    return self;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    CapSurface *surface = [[CapSurface alloc] initWithFrame:CGRectZero];
    surface.snapshotURL = _url;
    surface.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:surface];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [surface.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [surface.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [surface.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [surface.bottomAnchor constraintEqualToAnchor:self.view.keyboardLayoutGuide.topAnchor]
    ]];
}
@end
