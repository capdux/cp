// Type definitions for CP

export fn Ref(comptime T: type): type;
export fn RefMut(comptime T: type): type;
export fn OptRef(comptime T: type): type;
export fn OptRefMut(comptime T: type): type;
export fn SliceRef(comptime T: type): type;
export fn SliceRefMut(comptime T: type): type;
export fn reborrow(x: auto): @TypeOf(x.rb());
export fn reborrowMut(x: auto): @TypeOf(x.rbMut());
export fn intoConst(x: auto): @TypeOf(x.intoConst());
export fn asGeneralizedRef(x: auto): @TypeOf(x.asGeneralizedRef());
export fn asGeneralizedMut(x: auto): @TypeOf(x.asGeneralizedMut());
