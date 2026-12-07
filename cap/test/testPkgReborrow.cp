// cap/test/testPkgReborrow.cp — Tests for reborrow package
import { test, expect } from "cap:test";
import {
    Ref,
    RefMut,
    OptRef,
    OptRefMut,
    SliceRef,
    SliceRefMut,
    reborrow,
    reborrowMut,
    intoConst,
    asGeneralizedRef,
    asGeneralizedMut,
    Coerce,
} from "reborrow";

fn bumpMut(mut_ref: RefMut(i32)) {
    let r = mut_ref;
    r.set(r.get() + 10);
}

fn readConst(c_ref: Ref(i32)): i32 {
    return c_ref.get();
}

test("reborrow: Ref & RefMut reborrowing, intoConst, replace, swap", () => {
    let x: i32 = 5;
    let y: i32 = 20;
    let rx = RefMut(i32).init(&x);
    let ry = RefMut(i32).init(&y);

    // Reborrow mutably multiple times
    bumpMut(rx.rbMut());
    bumpMut(reborrowMut(&rx));
    expect(x == 25).toBe(true);

    // Reborrow immutably
    expect(readConst(rx.rb()) == 25).toBe(true);
    expect(readConst(reborrow(rx)) == 25).toBe(true);

    // Replace & swap
    expect(rx.replace(30) == 25).toBe(true);
    rx.swap(&ry);
    expect(x == 20).toBe(true);
    expect(y == 30).toBe(true);

    // Downgrade via intoConst & Coerce
    const cx = intoConst(rx);
    expect(cx.get() == 20).toBe(true);
    expect(cx.rb().get() == 20).toBe(true);
    expect(Coerce.toConst(i32, &x).* == 20).toBe(true);
    expect(Coerce.toRef(i32, &x).ptrEq(cx)).toBe(true);
    expect(asGeneralizedRef(cx).* == 20).toBe(true);
    let py = ry.asGeneralizedMut();
    py.* = 77;
    expect(asGeneralizedMut(&ry).* == 77).toBe(true);
    expect(y == 77).toBe(true);
});

test("reborrow: OptRef & OptRefMut reborrowing", () => {
    let v: i32 = 42;
    let om = OptRefMut(i32).some(&v);
    expect(om.isSome()).toBe(true);
    expect(om.getOr(0) == 42).toBe(true);

    let om2 = om.rbMut();
    expect(om2.setIfSome(99)).toBe(true);
    expect(om.rb().getOr(0) == 99).toBe(true);

    const oc = om.intoConst();
    expect(oc.isSome()).toBe(true);
    expect(oc.getOr(0) == 99).toBe(true);

    const none_opt = OptRef(i32).none();
    expect(none_opt.isNone()).toBe(true);
    expect(none_opt.getOr(-1) == -1).toBe(true);
});

test("reborrow: SliceRef & SliceRefMut reborrowing", () => {
    let buf: [4]u8 = [1, 2, 3, 4];
    let sm = SliceRefMut(u8).init(buf[0..4]);
    expect(sm.len() == 4).toBe(true);
    expect(sm.setAt(2, 33)).toBe(true);
    expect((sm.rb().at(2) ?? 0) == 33).toBe(true);

    const sc = sm.intoConst();
    const sub = sc.subslice(1, 3);
    expect(sub.len() == 2).toBe(true);
    expect((sub.at(0) ?? 0) == 2).toBe(true);
    expect((sub.at(1) ?? 0) == 33).toBe(true);
    expect(Coerce.sliceToConst(u8, buf[0..4]).len == 4).toBe(true);
});
