import {
    VERSION,
    AlignmentMode,
    AxisOption,
    AxisDirection,
    NodeRect,
    ScrollContainMode,
    EmblaOptions,
    EmblaEventType,
    EmblaCarousel,
} from "../../packages/embla-carousel/src/index.cp";
const std = @import("std");

fn main()! {
    const allocator = std.heap.page_allocator;
    try std.testing.expectEqualStrings("8.6.0", VERSION);

    // 1. Standard 4-slide horizontal carousel (container 400px, each slide 400px)
    const container = NodeRect.fromBox(0.0, 0.0, 400.0, 200.0);
    const slides: [4]NodeRect = [
        NodeRect.fromBox(0.0, 0.0, 400.0, 200.0),
        NodeRect.fromBox(400.0, 0.0, 400.0, 200.0),
        NodeRect.fromBox(800.0, 0.0, 400.0, 200.0),
        NodeRect.fromBox(1200.0, 0.0, 400.0, 200.0),
    ];

    let embla = try EmblaCarousel.init(allocator, container, slides[0..], EmblaOptions{
        align_mode: AlignmentMode.Start,
        contain_scroll: ScrollContainMode.TrimSnaps,
        loop: false,
    });
    defer embla.destroy();

    try std.testing.expectEqual(@as(usize, 4), embla.scrollSnapList().len);
    try std.testing.expectEqual(@as(usize, 0), embla.selectedScrollSnap());
    try std.testing.expect(!embla.canScrollPrev());
    try std.testing.expect(embla.canScrollNext());
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), embla.scrollProgress(), 1e-6);

    // Scroll next with animation physics
    try embla.scrollNext(false);
    try std.testing.expectEqual(@as(usize, 1), embla.selectedScrollSnap());
    try std.testing.expectEqual(@as(usize, 0), embla.previousScrollSnap());
    const frames = try embla.stepUntilSettled(500);
    try std.testing.expect(frames > 1 && frames < 500);
    try std.testing.expectApproxEqAbs(@as(f64, -400.0), embla.engine.location.get(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f64, 1.0 / 3.0), embla.scrollProgress(), 0.01);

    // SlidesInView / SlidesNotInView at snap 1
    const in_view = try embla.slidesInView(allocator);
    defer allocator.free(in_view);
    try std.testing.expectEqual(@as(usize, 1), in_view.len);
    try std.testing.expectEqual(@as(usize, 1), in_view[0]);

    const not_in_view = try embla.slidesNotInView(allocator);
    defer allocator.free(not_in_view);
    try std.testing.expectEqual(@as(usize, 3), not_in_view.len);

    // Jump to last slide
    try embla.scrollTo(3, true);
    try std.testing.expectEqual(@as(usize, 3), embla.selectedScrollSnap());
    try std.testing.expect(!embla.canScrollNext());
    try std.testing.expect(embla.canScrollPrev());
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), embla.scrollProgress(), 1e-6);

    // 2. Pointer drag gesture back toward slide 2
    try embla.pointerDown(100.0, 50.0, 0.0);
    try embla.pointerMove(320.0, 50.0, 32.0);
    try embla.pointerUp(48.0);
    * = try embla.stepUntilSettled(500);
    try std.testing.expect(embla.selectedScrollSnap() < 3);

    // Events emitted
    try std.testing.expect(embla.events.countEvents(EmblaEventType.Init) == 1);
    try std.testing.expect(embla.events.countEvents(EmblaEventType.Select) >= 2);
    try std.testing.expect(embla.events.countEvents(EmblaEventType.Settle) >= 2);

    // 3. Looping carousel mode (wrap around from 0 -> 3 via scrollPrev)
    let loop_embla = try EmblaCarousel.init(allocator, container, slides[0..], EmblaOptions{
        align_mode: AlignmentMode.Start,
        loop: true,
    });
    defer loop_embla.destroy();
    try std.testing.expect(loop_embla.engine.effective_loop);
    try std.testing.expect(loop_embla.canScrollPrev());
    try std.testing.expect(loop_embla.canScrollNext());
    try loop_embla.scrollPrev(true);
    try std.testing.expectEqual(@as(usize, 3), loop_embla.selectedScrollSnap());
    try loop_embla.scrollNext(true);
    try std.testing.expectEqual(@as(usize, 0), loop_embla.selectedScrollSnap());

    std.debug.print("testPkgEmblaCarousel PASS\n", .{});
}
